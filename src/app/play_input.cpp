#include "app/play_input.h"
#include "world/level.h"
#include "world/actor_decision.h"
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <cmath>

namespace woe {
void PlaySimulation::reset(std::uint64_t now) {
    last_=now;
    arrows_={};
    hudControl_=radiusControl_=false;
    if (hud_) hud_->focus_lost();
    clock_={};
    pendingTicks_=0;
    mouseRemainder_=0;
    actions_={};
    useHeld_=leftCtrl_=rightCtrl_=false;
    shiftLeft_=shiftRight_=altLeft_=altRight_=false;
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
    constexpr unsigned ticksPerUpdate=4;
    while (now>last_) {
        // Keep elapsed counts within the width of the PIT counter.
        const auto elapsed=std::min<std::uint64_t>(now-last_,1000000000);
        last_+=elapsed;
        pendingTicks_+=clock_.ticks(std::chrono::nanoseconds(elapsed));
        while (pendingTicks_) {
            const bool paced=hud_ && hud_->campaign.display_paced();
            if (paced && hud_->campaign.frame_pending()) return;
            const unsigned step=paced ? 1 : ticksPerUpdate;
            if (pendingTicks_<step) break;
            pendingTicks_-=step;
            if (modal()) {
                hud_->advance(step);
                if (hud_->result && !result_) finish(*hud_->result);
                if (result_ && !modal()) return;
                if (level_.requested_level() && !modal()) return;
                continue;
            }
            if (session_.player.dead()) {
                finish(2);
                return;
            }
            if (level_.sample_animations(pose())) itemAnimationTicks_+=60;
            level_.accrue_animation_ticks(ticksPerUpdate);
            level_.advance_countdown(ticksPerUpdate);
            session_.weapons.advance(ticksPerUpdate);
            sonar.update(level_,pose(),session_.player,session_.random,sonarVisibility);
            if (hud_) hud_->advance_instruments(ticksPerUpdate,level_,pose());
            map_keys();
            actions_.mouseTurn=int(std::trunc(mouseRemainder_));
            mouseRemainder_-=actions_.mouseTurn;
            level_.initialize_script(player_.pose());
            apply_reposition();
            level_.update_use(ticksPerUpdate,useHeld_,targets_,player_.pose());
            const bool repositioned=apply_reposition();
            if (level_.requested_level()) return;
            elapsedTicks_ += ticksPerUpdate;
            submit(level_.take_hud_commands());
            if (result_) return;
            if (hud_) {
                hud_->advance(ticksPerUpdate);
                if (modal()) continue;
            }
            session_.lighting->advance(ticksPerUpdate,session_.random); // 182Ah, after the HUD scan.
            // 184Eh samples a held trigger before 361Ch moves the player.
            if (leftCtrl_ || rightCtrl_) fire();
            player_.update(repositioned ? MotionInput{} : motion(),ticksPerUpdate,level_,camera_,
                           [this](CameraPose p){ return level_.update_cell(p); });
            apply_reposition();
            if (level_.requested_level()) return;
            const auto pose = player_.pose();
            const PlayerHitHandler hitPlayer=[this](std::int8_t power) {
                const auto lost=session_.player.take_hit(power,session_.random,session_.inventory);
                for (unsigned i=0;i<lost;++i) submit({{HudOpcode::message,{},0x400,items_.ecmDestroyed}});
                if (hud_ && !session_.player.damageSuppressed && hud_->state.mode!=HudMode::weapons &&
                    hud_->state.mode!=HudMode::inventory && hud_->state.mode!=HudMode::attack)
                    hud_->select(HudMode::attack);
            };
            level_.update_actors({pose,ticksPerUpdate,session_.player.difficulty(),session_.player.ecm_intervals()!=0,
                                  actors_,session_.random,session_.actorHeadingRandom,hitPlayer});
            level_.projectiles.advance(level_,ticksPerUpdate,pose,hitPlayer);
            level_.update_periodic(ticksPerUpdate,pose);
            apply_reposition();
            auto periodic=level_.take_hud_commands();
            if (!periodic.empty() && !session_.player.dead()) submit(std::move(periodic));
            if (result_) return;
            if (modal()) continue;
            const unsigned x=player_.pose().x>>16, y=player_.pose().y>>16;
            if (x<128 && y<128) {
                const auto ecm=session_.player.ecm_intervals();
                if (session_.player.environment_due(ticksPerUpdate)) {
                    if (const auto source=level_.sample_launcher())
                        level_.projectiles.burst(*source,camera_,actors_.projectile(13));
                }
                session_.player.update(ticksPerUpdate,level_.attribute(x,y,0),level_.attribute(x,y,5),session_.random);
                if (ecm && !session_.player.ecm_intervals()) submit({{HudOpcode::message,{},0x400,items_.ecmDrained}});
            }
            // 1D2Bh follows the suit update, even on the pass that took the lethal hit.
            if (session_.player.dead()) { finish(2); return; }
            if (x<128 && y<128) collect_automatic();
        }
    }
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
    const auto it=std::find_if(ground.begin(),ground.end(),[&](const GroundObject& object) {
        const auto& item=items_.items.at(object.id());
        return object.raw[1]==(here.x>>16) && object.raw[2]==(here.y>>16) && item.admitted && !item.automatic;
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
    const unsigned gain=unsigned(item.magnitude)<<8;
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
    hud.requestDrop=[this] { drop_selected(); };
    hud.requestItemUse=[this] { use_selected(); };
    hud.requestObjectScript=[this] { talk(); };
    hud.requestPickup=[this] { pickup(); };
    level_.initialize_script(player_.pose());
    apply_reposition();
    submit(level_.take_hud_commands());
}

void PlaySimulation::map_keys() {
    if (!hud_ || hud_->state.mode!=HudMode::automap) return;
    if (!hudControl_) { hud_->repeat_pan(pose()); return; }
    constexpr HudAction handlers[]={HudAction::panLeft,HudAction::panRight,HudAction::panUp,HudAction::panDown};
    const unsigned panAxes=radiusControl_ ? 2 : 4;
    for (unsigned i=0;i<panAxes;++i) if (arrows_[i]) hud_->map_action(handlers[i],pose());
}

MotionInput PlaySimulation::motion() const {
    auto input=actions_;
    input.turnLeft=arrows_[0];
    input.turnRight=arrows_[1];
    const bool map=hud_ && hud_->state.mode==HudMode::automap;
    input.forward=(input.forward || arrows_[2]) && !(map && radiusControl_);
    input.backward=(input.backward || arrows_[3]) && !(map && radiusControl_);
    if (!hud_) return input;
    if ((hud_->state.mode==HudMode::systems || hud_->state.mode==HudMode::inventory ||
         hud_->state.mode==HudMode::weapons) && hudControl_) input.forward=input.backward=false;
    if (map && hudControl_) {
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
    for (unsigned id:{0,2,3})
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
        const bool pressed=down && !leftCtrl_ && !rightCtrl_;
        (code==SDL_SCANCODE_LCTRL?leftCtrl_:rightCtrl_)=down;
        if (pressed) fire();
        return;
    }
    if (down && code==SDL_SCANCODE_F8 && weaponReplay_ && hud_) {
        session_.weapons.consume_for_attack(hud_->state.mode==HudMode::attack,4,4,session_.player,session_.random);
        return;
    }
    if (down && code==SDL_SCANCODE_T) { talk(); return; }
    if (down && code==SDL_SCANCODE_P) { pickup(); return; }
    constexpr SDL_Scancode keys[]={SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN};
    for (unsigned i=0;i<4;++i) if (code==keys[i]) arrows_[i]=down;
    if (hud_) {
        if (code==SDL_SCANCODE_TAB) hudControl_=down;
        if (code==SDL_SCANCODE_R) radiusControl_=down;
        if (down) {
            if (code>=SDL_SCANCODE_F1 && code<=SDL_SCANCODE_F7)
                hud_->select(static_cast<HudMode>(code-SDL_SCANCODE_F1));
            if (code==SDL_SCANCODE_PAGEUP) hud_->contrast(5);
            if (code==SDL_SCANCODE_PAGEDOWN) hud_->contrast(-5);
            if (code==SDL_SCANCODE_INSERT) hud_->cycle_mode(1);
            if (code==SDL_SCANCODE_DELETE) hud_->cycle_mode(-1);
            if (code==SDL_SCANCODE_F9) hud_->previous_message();
            if ((hud_->state.mode==HudMode::attack || hud_->state.mode==HudMode::weapons) &&
                code>=SDL_SCANCODE_1 && code<=SDL_SCANCODE_7)
                session_.weapons.select(code-SDL_SCANCODE_1);
            if (hud_->state.mode==HudMode::weapons && hudControl_) {
                if (code==SDL_SCANCODE_UP) session_.weapons.cycle(1);
                if (code==SDL_SCANCODE_DOWN) session_.weapons.cycle(-1);
            }
            if (hud_->state.mode==HudMode::inventory) {
                if (code==SDL_SCANCODE_D) { drop_selected(); return; }
                if (code==SDL_SCANCODE_U) { use_selected(); return; }
                if (code>=SDL_SCANCODE_1 && code<=SDL_SCANCODE_0)
                    session_.inventory.select(code-SDL_SCANCODE_1);
                if (hudControl_ && code==SDL_SCANCODE_UP) session_.inventory.next();
                if (hudControl_ && code==SDL_SCANCODE_DOWN) session_.inventory.previous();
            }
            if (hud_->state.mode==HudMode::systems) {
                if (code>=SDL_SCANCODE_1 && code<=SDL_SCANCODE_8)
                    hud_->state.selectedSystem=code-SDL_SCANCODE_1;
                if (hudControl_ && code==SDL_SCANCODE_UP) hud_->state.selectedSystem=(hud_->state.selectedSystem+7)%8;
                if (hudControl_ && code==SDL_SCANCODE_DOWN) hud_->state.selectedSystem=(hud_->state.selectedSystem+1)%8;
            }
            if (hud_->state.mode==HudMode::automap) {
                if (code==SDL_SCANCODE_M) hud_->map_action(HudAction::mark,pose());
                if (code==SDL_SCANCODE_C) hud_->map_action(HudAction::clear,pose());
                if (code==SDL_SCANCODE_HOME || code==SDL_SCANCODE_KP_7) hud_->map_action(HudAction::centre,pose());
                if (code==SDL_SCANCODE_S) { hud_->map_action(HudAction::scan,pose()); return; }
                if (radiusControl_ && (code==SDL_SCANCODE_UP || (code==SDL_SCANCODE_R && arrows_[2]))) hud_->map_action(HudAction::radius,pose());
                if (radiusControl_ && (code==SDL_SCANCODE_DOWN || (code==SDL_SCANCODE_R && arrows_[3])))
                    sonar.adjust(-1);
            }
        }
    }
    switch (code) {
        case SDL_SCANCODE_SPACE: useHeld_=down; break;
        case SDL_SCANCODE_W: actions_.forward=down; break;
        case SDL_SCANCODE_S: actions_.backward=down; break;
        case SDL_SCANCODE_A: actions_.strafeLeft=down; break;
        case SDL_SCANCODE_D: actions_.strafeRight=down; break;
        case SDL_SCANCODE_LALT: altLeft_=down; break;
        case SDL_SCANCODE_RALT: altRight_=down; break;
        case SDL_SCANCODE_LSHIFT: shiftLeft_=down; break;
        case SDL_SCANCODE_RSHIFT: shiftRight_=down; break;
        default: return;
    }
    actions_.fast=shiftLeft_ || shiftRight_;
    actions_.strafe=altLeft_ || altRight_;
}

void PlaySimulation::mouse(float dx) {
    // Relative device units, independent of logical presentation and viewport.
    if (result_) return;
    mouseRemainder_=std::fmod(mouseRemainder_-dx,4096.0);
}

void PlaySimulation::enter_level(std::uint64_t now) {
    transitionStarted_=false;
    sight_={};
    leftCtrl_=rightCtrl_=false;
    last_=now;
    pendingTicks_=0;
    targets_={};
    player_.arrive(level_.start_pose());
    level_.bind_lighting(session_.lighting);
    level_.bind_inventory(session_.inventory,items_);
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

InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation, bool& active, bool poseTour,float scaleX,float scaleY) {
    using vortex::input::SDLInput;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        input.handleEvent(event,active);
        if (event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return InputResult::quit;
        if (event.type==SDL_EVENT_WINDOW_FOCUS_LOST || event.type==SDL_EVENT_WINDOW_FOCUS_GAINED) {
            if (event.window.windowID==input.windowId()) active=false;
            continue;
        }
        if (event.type==SDL_EVENT_KEY_DOWN && event.key.windowID==input.windowId() &&
            event.key.scancode==SDL_SCANCODE_ESCAPE && !simulation.modal()) return InputResult::quit;
        if (!active) continue;
        if ((event.type==SDL_EVENT_KEY_DOWN || event.type==SDL_EVENT_KEY_UP) &&
            event.key.windowID==input.windowId() && (!event.key.repeat || simulation.modal())) {
            simulation.advance(event.key.timestamp);
            if (poseTour && event.type==SDL_EVENT_KEY_DOWN && event.key.scancode==SDL_SCANCODE_F12 && !simulation.modal() && !simulation.game_result())
                return InputResult::next_pose;
            simulation.key(event.key.scancode,event.type==SDL_EVENT_KEY_DOWN);
        } else if (event.type==SDL_EVENT_MOUSE_MOTION && event.motion.windowID==input.windowId()) {
            simulation.advance(event.motion.timestamp);
            simulation.pointer(event.motion.xrel*scaleX,event.motion.yrel*scaleY);
        } else if ((event.type==SDL_EVENT_MOUSE_BUTTON_DOWN || event.type==SDL_EVENT_MOUSE_BUTTON_UP) &&
                   event.button.windowID==input.windowId()) {
            simulation.advance(event.button.timestamp);
            const unsigned release=event.type==SDL_EVENT_MOUSE_BUTTON_UP?128:0;
            if (event.button.button==SDL_BUTTON_LEFT) simulation.button(release+1);
            if (event.button.button==SDL_BUTTON_RIGHT) simulation.button(release+2);
        }
    }
    const auto captureStatus=input.updateCapture(true);
    if (captureStatus==SDLInput::CaptureStatus::Failed) return InputResult::capture_failed;
    const auto now=SDL_GetTicksNS();
    if (captureStatus==SDLInput::CaptureStatus::Ready) {
        if (!active) simulation.reset(now);
        active=true;
        simulation.advance(now);
    } else {
        active=false;
        simulation.reset(now);
        SDL_Delay(8);
    }
    return InputResult::ready;
}
}
