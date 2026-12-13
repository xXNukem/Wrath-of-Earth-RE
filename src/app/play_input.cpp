#include "app/play_input.h"
#include "world/actor_decision.h"
#include "world/level.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace woe {
namespace {
bool same_cell(const GroundObject& object, CameraPose player) {
    return object.raw[1] == (player.x >> 16) && object.raw[2] == (player.y >> 16);
}
}

void PlaySimulation::reset(std::uint64_t now) {
    clock_.reset(now);
    keys_.clear();
    infraredRelease_ = false;
    if (hud_) hud_->focus_lost();
    turn_.reset();
    player_.stop();
}

void PlaySimulation::finish(unsigned result) {
    result_=result;
    if (result==2) player_.stop();
    if (hud_ && !hud_->result) hud_->finish(result);
    if (result) session_.player.health=result==1 ? 0xffff : 0;
}
void PlaySimulation::submit(std::vector<HudCommand> commands) {
    if (hud_) {
        hud_->submit(std::move(commands));
        if (hud_->result) finish(*hud_->result);
    } else {
        for (const auto& command:commands)
            if (command.op==HudOpcode::finish) finish(command.args[0]);
    }
}
bool PlaySimulation::ready_to_load() {
    const auto next=level_.requested_level();
    if (!next || result_ || session_.player.dead()) return false;
    if (!transitionStarted_) {
        auto commands=level_.take_hud_commands();
        if (*next==4) {
            // 6BE0h fades the outgoing palette; 147Bh queues these before 54D3h.
            commands.push_back({HudOpcode::transitionFade,{},0,{}});
            commands.push_back({HudOpcode::movie,{0x3441,20},0,{}});
            commands.push_back({HudOpcode::movie,{0x3941,120},0,{}});
        }
        submit(std::move(commands));
        transitionStarted_=true;
    }
    return !modal();
}
void PlaySimulation::advance(std::uint64_t now) {
    if ((result_ && !modal()) || ready_to_load()) return;
    // One IRQ per paced image or four per game update. Stop before
    // consuming the next tick until the outgoing image has been seen.
    constexpr std::uint64_t nanosecondsPerSecond = 1000000000;
    clock_.run(now, nanosecondsPerSecond, [&]() -> std::uint16_t {
        if (!hud_ || !hud_->campaign.display_paced()) return 4u;
        return hud_->campaign.frame_pending() ? 0u : 1u;
    },[&](std::uint16_t ticks){return update(ticks);});
}

bool PlaySimulation::update(std::uint16_t ticks) {
    if (modal()) {
        hud_->advance(ticks);
        if (hud_->result && !result_) finish(*hud_->result);
        if (result_ && !modal()) return false;
        if (level_.requested_level() && !modal()) return false;
        return true;
    }
    if (session_.player.dead()) {
        finish(2);
        return false;
    }
    session_.player.begin_view();
    if (level_.sample_animations(pose())) itemAnimationTicks_ += Level::animation_interval;
    level_.accrue_animation_ticks(ticks);
    level_.advance_countdown(ticks);
    session_.weapons.advance(ticks);
    sonar.update(level_,pose(),session_.player,session_.random,sonarVisibility);
    if (hud_) hud_->advance_instruments(ticks,level_,pose());
    map_keys();
    const auto mouseTurn=turn_.take();
    level_.initialize_script(player_.pose());
    apply_reposition();
    level_.update_use(ticks,keys_[SDL_SCANCODE_SPACE],targets_,player_.pose());
    const bool repositioned=apply_reposition();
    if (level_.requested_level()) return false;
    elapsedTicks_ += ticks;
    submit(level_.take_hud_commands());
    if (result_) return false;
    if (hud_) {
        hud_->advance(ticks);
        if (modal()) return true;
    }
    session_.lighting->advance(ticks, session_.random, session_.player.infrared_active());
    // 184Eh samples a held trigger before 361Ch moves the player.
    if (keys_.any({SDL_SCANCODE_LCTRL,SDL_SCANCODE_RCTRL})) fire();
    sample_infrared();
    player_.update(repositioned ? MotionInput{} : motion(mouseTurn),ticks,level_,camera_,
                   [this](CameraPose p){ return level_.update_cell(p); });
    apply_reposition();
    if (level_.requested_level()) return false;

    update_actors_and_scripts(ticks);
    if (result_) return false;
    if (modal()) return true;
    return update_environment(ticks);
}

void PlaySimulation::update_actors_and_scripts(std::uint16_t ticks) {
    const auto pose = player_.pose();
    const PlayerHitHandler hitPlayer=[this](std::int8_t power) {
        const auto lost=session_.player.take_hit(power,session_.random,session_.inventory);
        for (unsigned i=0;i<lost;++i) submit({{HudOpcode::message,{},0x400,items_.ecmDestroyed}});
        if (hud_ && !session_.player.damageSuppressed && hud_->state.mode!=HudMode::weapons &&
            hud_->state.mode!=HudMode::inventory && hud_->state.mode!=HudMode::attack)
            hud_->select(HudMode::attack);
    };
    level_.update_actors({pose,ticks,session_.player.difficulty(),session_.player.ecm_intervals()!=0,
                          actors_,session_.random,session_.actorHeadingRandom,hitPlayer});
    level_.projectiles.advance(level_,ticks,pose,hitPlayer);
    level_.update_periodic(ticks,pose);
    apply_reposition();
    auto periodic=level_.take_hud_commands();
    if (!periodic.empty() && !session_.player.dead()) submit(std::move(periodic));
}

bool PlaySimulation::update_environment(std::uint16_t ticks) {
    const auto here = pose();
    const unsigned x = here.x >> 16, y = here.y >> 16;
    const bool inside = x < 128 && y < 128;
    if (inside) {
        const auto ecm=session_.player.ecm_intervals();
        if (session_.player.environment_due(ticks)) {
            if (const auto source=level_.sample_launcher())
                level_.projectiles.burst(*source,camera_,actors_.projectile(13));
        }
        session_.player.update(ticks,level_.attribute(x,y,0),level_.attribute(x,y,5),session_.random);
        if (ecm && !session_.player.ecm_intervals()) submit({{HudOpcode::message,{},0x400,items_.ecmDrained}});
    }
    // 1D2Bh follows the suit update, even on the pass that took the lethal hit.
    if (session_.player.dead()) { finish(2); return false; }
    if (inside) collect_automatic();
    return true;
}

bool PlaySimulation::apply_reposition() {
    const auto destination=level_.take_reposition();
    if (!destination) return false;
    player_.reposition(*destination);
    targets_={};
    sight_={};
    return true;
}

void PlaySimulation::pickup_message(unsigned id, unsigned duration) {
    if (!hud_) return;
    submit({{HudOpcode::message,{},duration,items_.pickup_text(id)}});
}

void PlaySimulation::talk() {
    if (result_ || modal() || level_.requested_level()) return;
    if (auto id=level_.nearby_speaker(pose())) {
        level_.item_event(ScriptEvent::object,*id & 255,pose());
        submit(level_.take_hud_commands());
    }
}

void PlaySimulation::pickup() {
    if (result_ || modal() || level_.requested_level()) return;
    auto& ground=level_.ground_objects();
    if (ground.empty()) return;
    const auto here=pose();
    // A manual pickup skips automatic items, even if they precede the selected item.
    const auto it=std::find_if(ground.begin(),ground.end(),[&](const GroundObject& object) {
        const auto& item=items_.items.at(object.id());
        return same_cell(object, here) && item.admitted && !item.automatic;
    });
    unsigned id=0xfa;
    if (it!=ground.end()) {
        id=it->id();
        if (!session_.inventory.insert(id)) return;
        ground.erase(it);
    }
    level_.item_event(ScriptEvent::pickup,id,here,targets_);
    submit(level_.take_hud_commands());
    if (id!=0xfa) pickup_message(id,0x200);
}

void PlaySimulation::drop_selected(unsigned deviceCounter) {
    auto& inventory=session_.inventory;
    const auto slot=inventory.selected();
    const auto id=inventory.slots()[slot];
    const auto here=pose();
    if (id==Inventory::empty || (here.x>>16)>=128 || (here.y>>16)>=128) return;
    level_.ground_objects().push_back({{id,std::uint8_t(here.x>>16),std::uint8_t(here.y>>16)},std::uint8_t(deviceCounter)});
    inventory.clear(slot);
    level_.item_event(ScriptEvent::drop,id,here,targets_);
    submit(level_.take_hud_commands());
}

void PlaySimulation::use_selected() {
    auto& inventory=session_.inventory;
    const auto id=inventory.slots()[inventory.selected()];
    if (id==Inventory::empty) return;
    if (id==0x17) {
        const auto& text=session_.player.activate_ecm() ? items_.ecmReady : items_.ecmLow;
        submit({{HudOpcode::message,{},0x400,text}});
    } else if (id==0x2d || id==0x36 || id==0x37) {
        session_.player.restore_suit();
        session_.weapons.restore_plasma();
        if (id==0x37) inventory.clear(inventory.selected());
        else inventory.replace_selected(id==0x2d ? 0x36 : 0x37);
    } else if (id==0x16 || id==0x18) {
        const bool mine=id==0x16;
        const bool registerDevice=level_.device_ready(id);
        if (!mine && !registerDevice) return;
        inventory.replace_selected(mine ? 0x1b : 0x19);
        submit({{HudOpcode::message,{},0x400,mine ? items_.mineArmed : items_.launcherArmed}});
        drop_selected(registerDevice ? (mine ? 1 : 20) : 0);
    } else {
        level_.item_event(ScriptEvent::itemUse,id,pose(),targets_);
        submit(level_.take_hud_commands());
    }
}

std::vector<GroundObject>::iterator PlaySimulation::ground_candidate() {
    const auto here=pose();
    auto& ground=level_.ground_objects();
    return std::find_if(ground.begin(),ground.end(),[&](const GroundObject& object){
        return object.raw[1]==(here.x>>16) && object.raw[2]==(here.y>>16) &&
               items_.items.at(object.id()).admitted;
    });
}

void PlaySimulation::collect_automatic() {
    // BEAEh stops at the first admitted object in the player's cell, even when full.
    const auto it=ground_candidate();
    if (it==level_.ground_objects().end()) return;
    const auto id=it->id();
    const auto& item=items_.items.at(id);
    if (!item.automatic) return;
    const auto gain = static_cast<std::uint16_t>(item.magnitude << 8);
    bool consumed;
    if (item.effect==2) consumed=session_.player.recharge(gain);
    else if (item.effect>=4 && item.effect<=6) consumed=session_.player.heal(gain);
    else consumed=session_.weapons.collect_ammo(item);
    if (consumed) {
        level_.ground_objects().erase(it);
        pickup_message(id,0x180);
    }
}

void PlaySimulation::prepare_item_readouts(const UseTargets& targets) {
    if (!hud_) return;
    auto& state=hud_->state;
    const auto it=ground_candidate();
    const bool space=session_.inventory.count(Inventory::empty)!=0;
    state.speakerNearby=level_.nearby_speaker(pose()).has_value();
    state.groundItem.reset();
    state.pickupHint=false;
    if (it!=level_.ground_objects().end()) {
        state.groundItem=it->id();
        state.pickupHint=space && !items_.items.at(it->id()).automatic;
    } else if (space || level_.ground_objects().empty()) {
        state.pickupHint=level_.pickup_hint(pose(),targets);
    }
}

void PlaySimulation::attach_hud(HudSession& hud) {
    hud_=&hud;
    hud.state.weapons=&session_.weapons;
    hud.state.sight=&sight_;
    hud.state.inventory=&session_.inventory;
    hud.state.items=&items_;
    hud.selectSlot=[this](unsigned slot) { session_.inventory.select(slot); };
    hud.selectWeapon=[this](unsigned id) { session_.weapons.select(id); };
    // Shared HUD releases toggle the same request, so pairs cancel before sampling.
    hud.requestInfrared = [this] { infraredRelease_ = !infraredRelease_; };
    hud.requestDrop=[this] { drop_selected(); };
    hud.requestItemUse=[this] { use_selected(); };
    hud.requestObjectScript=[this] { talk(); };
    hud.requestPickup=[this] { pickup(); };
    level_.initialize_script(player_.pose());
    apply_reposition();
    submit(level_.take_hud_commands());
}

void PlaySimulation::sample_infrared() {
    if (std::exchange(infraredRelease_, false)) session_.player.request_infrared_toggle();
    // 27F5h–2832h counts handler visits, including key-up passes.
    if (infraredRepeat_) {
        --infraredRepeat_;
    } else if (!weaponReplay_ && keys_[SDL_SCANCODE_F8] && session_.player.request_infrared_toggle()) {
        infraredRepeat_ = 9;
    }
}

void PlaySimulation::map_keys() {
    if (!hud_ || hud_->state.mode!=HudMode::automap) return;
    if (!keys_[SDL_SCANCODE_TAB]) { hud_->repeat_pan(pose()); return; }
    constexpr SDL_Scancode arrows[]={SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN};
    constexpr HudAction handlers[]={HudAction::panLeft,HudAction::panRight,HudAction::panUp,HudAction::panDown};
    const unsigned panAxes=keys_[SDL_SCANCODE_R] ? 2 : 4;
    for (unsigned i=0;i<panAxes;++i) if (keys_[arrows[i]]) hud_->map_action(handlers[i],pose());
}

MotionInput PlaySimulation::motion(int mouseTurn) const {
    MotionInput input;
    input.mouseTurn=mouseTurn;
    input.turnLeft=keys_[SDL_SCANCODE_LEFT];
    input.turnRight=keys_[SDL_SCANCODE_RIGHT];
    input.strafeLeft=keys_[SDL_SCANCODE_A];
    input.strafeRight=keys_[SDL_SCANCODE_D];
    input.strafe=keys_.any({SDL_SCANCODE_LALT,SDL_SCANCODE_RALT});
    input.fast=keys_.any({SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT});
    const bool map=hud_ && hud_->state.mode==HudMode::automap;
    const bool radius=map && keys_[SDL_SCANCODE_R];
    input.forward=keys_.any({SDL_SCANCODE_W,SDL_SCANCODE_UP}) && !radius;
    input.backward=keys_.any({SDL_SCANCODE_S,SDL_SCANCODE_DOWN}) && !radius;
    if (!hud_) return input;
    if ((hud_->state.mode==HudMode::systems || hud_->state.mode==HudMode::inventory ||
         hud_->state.mode==HudMode::weapons) && keys_[SDL_SCANCODE_TAB]) input.forward=input.backward=false;
    if (map && keys_[SDL_SCANCODE_TAB]) {
        input.turnLeft=input.turnRight=input.forward=input.backward=false;
        input.strafeLeft=input.strafeRight=false;
    }
    if (!hud_->dragging()) return input;
    const auto point=*hud_->state.cursor;
    const auto r=hud_->movement_region();
    if (r==0 || r==4 || r==5) input.visorSpeed=(point[1]-91)*138;
    if (r==2) input.visorSpeed=(point[1]-130)*140;
    if (r==1) input.visorStrafe=(point[0]-223)*182;
    if (r==3) input.visorStrafe=(point[0]-97)*177;
    if (r==4 || r==6) input.visorTurn=(97-point[0])*15;
    if (r==5 || r==7) input.visorTurn=(223-point[0])*16;
    return input;
}

void PlaySimulation::button(unsigned event) {
    if (hud_ && !result_) hud_->button(event,pose(),[&]{
        level_.use_from_pointer(targets_,pose());
        apply_reposition();
        submit(level_.take_hud_commands());
    });
}
void PlaySimulation::pointer(float dx,float dy) {
    if (result_) return;
    if (hud_) hud_->move(dx,dy); else mouse(dx);
}

void PlaySimulation::update_sight(const std::vector<SightCandidate>& candidates) {
    const bool step=sightInterval_.advance(elapsedTicks_-lastSightTick_,20);
    lastSightTick_=elapsedTicks_;
    if (!hud_ || hud_->state.mode!=HudMode::attack) {
        sight_.column=128; // 83C8h recenters on mode changes.
        return;
    }
    // A370h leaves the acquisition pointers untouched on a skipped panel draw.
    if (hud_->state.radar()==InstrumentStatus::offline || !hud_->state.playback->open(17)) return;
    const auto id=session_.weapons.selected();
    sight_.update(id,session_.weapons.catalog[id].sightSelector,candidates,step);
}

void PlaySimulation::fire() {
    if (!hud_ || hud_->state.mode!=HudMode::attack || modal() || result_) return;
    if (session_.weapons.selected()<5 && session_.player.condition(SuitSystem::radar)<=0x4000)
        sight_.column=128;
    if (level_.projectiles.fire(session_.weapons,session_.player,session_.random,camera_,pose(),sight_))
        level_.alert_actors(pose());
}

void PlaySimulation::enable_weapon_replay() {
    weaponReplay_=true;
    for (unsigned id : {0u, 2u, 3u})
        for (int pickup=0;pickup<4;++pickup) session_.weapons.collect_ammo(items_.items[id]);
    if (hud_) hud_->select(HudMode::attack);
}

void PlaySimulation::key(SDL_Scancode code,bool down) {
    if (modal() && down) {
        hud_->dismiss();
        return;
    }
    if (result_ || level_.requested_level()) return;
    if (code==SDL_SCANCODE_LCTRL || code==SDL_SCANCODE_RCTRL) {
        const bool pressed=down && !keys_.any({SDL_SCANCODE_LCTRL,SDL_SCANCODE_RCTRL});
        keys_.update(code,down,false);
        if (pressed) fire();
        return;
    }
    if (down && code==SDL_SCANCODE_F8 && weaponReplay_ && hud_) {
        session_.weapons.consume_for_attack(hud_->state.mode==HudMode::attack,4,4,session_.player,session_.random);
        return;
    }
    if (down && code==SDL_SCANCODE_T) { talk(); return; }
    if (down && code==SDL_SCANCODE_P) { pickup(); return; }
    // Update the modifiers first. A panel may consume D or S before movement sees it.
    const bool modifier = code == SDL_SCANCODE_TAB || code == SDL_SCANCODE_R;
    if (hud_) {
        if (modifier) keys_.update(code, down, false);
        if (down && hud_key(code)) return;
    }
    if (!modifier) keys_.update(code, down, false);
}

bool PlaySimulation::hud_key(SDL_Scancode code) {
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F7) {
        hud_->select(static_cast<HudMode>(code - SDL_SCANCODE_F1));
    }
    switch (code) {
    case SDL_SCANCODE_PAGEUP: hud_->contrast(5); break;
    case SDL_SCANCODE_PAGEDOWN: hud_->contrast(-5); break;
    case SDL_SCANCODE_INSERT: hud_->cycle_mode(1); break;
    case SDL_SCANCODE_DELETE: hud_->cycle_mode(-1); break;
    case SDL_SCANCODE_F9: hud_->previous_message(); break;
    default: break;
    }

    const bool control = keys_[SDL_SCANCODE_TAB];
    switch (hud_->state.mode) {
    case HudMode::weapons:
        if (control && code == SDL_SCANCODE_UP) session_.weapons.cycle(1);
        if (control && code == SDL_SCANCODE_DOWN) session_.weapons.cycle(-1);
        [[fallthrough]];
    case HudMode::attack:
        if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_7) {
            session_.weapons.select(code - SDL_SCANCODE_1);
        }
        break;
    case HudMode::inventory:
        if (code == SDL_SCANCODE_D) {
            drop_selected();
            return true;
        }
        if (code == SDL_SCANCODE_U) {
            use_selected();
            return true;
        }
        if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_0) {
            session_.inventory.select(code - SDL_SCANCODE_1);
        }
        if (control && code == SDL_SCANCODE_UP) session_.inventory.next();
        if (control && code == SDL_SCANCODE_DOWN) session_.inventory.previous();
        break;
    case HudMode::systems: {
        auto& selected = hud_->state.selectedSystem;
        if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_8) selected = code - SDL_SCANCODE_1;
        if (control && code == SDL_SCANCODE_UP) selected = (selected + 7) % 8;
        if (control && code == SDL_SCANCODE_DOWN) selected = (selected + 1) % 8;
        break;
    }
    case HudMode::automap: return map_key(code);
    default: break;
    }
    return false;
}

bool PlaySimulation::map_key(SDL_Scancode code) {
    switch (code) {
    case SDL_SCANCODE_M: hud_->map_action(HudAction::mark, pose()); break;
    case SDL_SCANCODE_C: hud_->map_action(HudAction::clear, pose()); break;
    case SDL_SCANCODE_HOME:
    case SDL_SCANCODE_KP_7: hud_->map_action(HudAction::centre, pose()); break;
    case SDL_SCANCODE_S:
        hud_->map_action(HudAction::scan, pose());
        return true;
    default: break;
    }

    // R can be pressed either before the direction or while it is held.
    if (keys_[SDL_SCANCODE_R]) {
        const auto pressed = [&](SDL_Scancode arrow) {
            return code == arrow || (code == SDL_SCANCODE_R && keys_[arrow]);
        };
        if (pressed(SDL_SCANCODE_UP)) hud_->map_action(HudAction::radius, pose());
        if (pressed(SDL_SCANCODE_DOWN)) sonar.adjust(-1);
    }
    return false;
}

void PlaySimulation::mouse(float dx) {
    // Relative device units, independent of logical presentation and viewport.
    if (result_) return;
    turn_.add(-dx);
}

void PlaySimulation::bind_session() {
    level_.bind_lighting(session_.lighting);
    level_.bind_inventory(session_.inventory, items_);
}

void PlaySimulation::enter_level(std::uint64_t now) {
    transitionStarted_=false;
    infraredRelease_ = false;
    sight_={};
    keys_.update(SDL_SCANCODE_LCTRL,false,false);
    keys_.update(SDL_SCANCODE_RCTRL,false,false);
    clock_.rebase(now);
    targets_={};
    player_.arrive(level_.start_pose());
    bind_session();
    if (hud_) hud_->change_level();
    level_.initialize_script(pose());
    apply_reposition();
    submit(level_.take_hud_commands());
}

void PlaySimulation::relocate(CameraPose pose, std::uint64_t now) {
    reset(now);
    sight_={};
    player_ = PlayerMotion(pose);
    targets_ = {};
}

InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation, bool poseTour,float scaleX,float scaleY) {
    using vortex::input::PumpStatus;
    vortex::input::TimedControls controls;
    controls.scaleX=scaleX;
    controls.scaleY=scaleY;
    controls.closeAnyWindow=true;
    controls.advance=[&](Uint64 now){ simulation.advance(now); };
    controls.reset=[&](Uint64 now){ simulation.reset(now); };
    controls.intercept=[&](const SDL_KeyboardEvent& event) {
        return event.type==SDL_EVENT_KEY_DOWN && event.scancode==SDL_SCANCODE_ESCAPE && !simulation.modal();
    };
    controls.acceptRepeat=[&]{ return simulation.modal(); };
    controls.key=[&](SDL_Scancode key,bool down) {
        if (poseTour && down && key==SDL_SCANCODE_F12 && !simulation.modal() && !simulation.game_result()) return false;
        simulation.key(key,down);
        return true;
    };
    controls.motion=[&](float dx,float dy){ simulation.pointer(dx,dy); };
    controls.button=[&](Uint8 button,bool down) {
        const unsigned release=down ? 0:128;
        if (button==SDL_BUTTON_LEFT) simulation.button(release+1);
        if (button==SDL_BUTTON_RIGHT) simulation.button(release+2);
    };
    switch (input.pumpTimed(controls)) {
        case PumpStatus::quit: return InputResult::quit;
        case PumpStatus::stopped: return InputResult::next_pose;
        case PumpStatus::failed: return InputResult::capture_failed;
        case PumpStatus::waiting: SDL_Delay(8); break;
        case PumpStatus::ready: break;
    }
    return InputResult::ready;
}
}
