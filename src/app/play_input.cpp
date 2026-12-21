#include "app/play_input.h"
#include "resources/sound.h"
#include "world/actor_decision.h"
#include "world/level.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace woe {
namespace {
struct PanBinding { SDL_Scancode key; HudAction action; };
constexpr PanBinding panKeys[] = {
    {SDL_SCANCODE_LEFT, HudAction::panLeft}, {SDL_SCANCODE_RIGHT, HudAction::panRight},
    {SDL_SCANCODE_UP, HudAction::panUp}, {SDL_SCANCODE_DOWN, HudAction::panDown}
};

bool vertical(SDL_Scancode code) {
    return code == SDL_SCANCODE_UP || code == SDL_SCANCODE_DOWN;
}

bool same_cell(const GroundObject& object, CameraPose player) {
    return object.raw[1] == (player.x >> 16) && object.raw[2] == (player.y >> 16);
}
}

void PlaySimulation::record(SaveSlot& slot, std::uint64_t now) {
    journal_ = &slot;
    epoch_ = now;
    offset_ = 0;
    bool hasCellAnimations = false;
    for (const auto& event : slot.events) {
        offset_ = std::max(offset_,event.time);
        if (event.kind == SessionEvent::Kind::cellAnimations) hasCellAnimations = true;
    }
    last_ = offset_;
    reset(now);
    end_replay();
    if (!hasCellAnimations) slot.append({SessionEvent::Kind::cellAnimations});
    record_context();
}

void PlaySimulation::record_context() {
    if (!journal_) return;
    if (contextual())
        journal_->append({SessionEvent::Kind::instruments, 0, pinned() ? 2 : int(interacting_)});
    else journal_->append({SessionEvent::Kind::controls, 0, int(modern_), int(interacting_)});
}

void PlaySimulation::log_time(SessionEvent::Kind kind, std::uint64_t now, int level) {
    if (!journal_) return;
    if (now > epoch_) last_ = std::max(last_,offset_ + (now-epoch_));
    journal_->append({kind,last_,level});
}

void PlaySimulation::reset(std::uint64_t now) {
    log_time(SessionEvent::Kind::reset,now);
    clock_.reset(now);
    infraredRelease_ = false;
    interacting_ = pinned_ = false;
    clear_controls();
}

void PlaySimulation::clear_controls() {
    keys_.clear();
    volumeKey_ = false;
    if (hud_) {
        hud_->focus_lost();
        hud_->show_cursor(!camera_active());
    }
    previousView_.reset();
    turn_.reset();
    player_.stop();
}

void PlaySimulation::replay_controls(const SessionEvent& event) {
    // Older MODERN journals dispatched inventory shortcuts globally. 001E
    // also let the trigger bypass ATTACK. Only replay those recorded effects.
    using Kind = SessionEvent::Kind;
    if (event.kind == Kind::controls) {
        set_controls(event.a != 0, event.b != 0, false, event.a ? Rules::preContext : Rules::current);
    } else {
        set_controls(true, event.a != 0, event.a == 2,
                     event.kind == Kind::modern ? Rules::unrestricted : Rules::current);
    }
}

void PlaySimulation::end_replay() {
    cellAnimations_ = true;
    legacyReplay_ = false;
    rules_ = Rules::current;
}

void PlaySimulation::controls(bool modern, bool interacting, bool pinned) {
    set_controls(modern, interacting, pinned, Rules::current);
}

void PlaySimulation::set_controls(bool modern, bool interacting, bool pinned, Rules rules) {
    interacting = modern && interacting && hud_ && !modal() && !result_;
    pinned = interacting && pinned;
    if (!legacyReplay_ && modern_ == modern && interacting_ == interacting && pinned_ == pinned &&
        rules_ == rules) return;
    pinned_ = pinned;
    rules_ = rules;
    legacyReplay_ = false;
    modern_ = modern;
    interacting_ = interacting;
    clear_controls();
    record_context();
}

void PlaySimulation::finish(unsigned result) {
    if (!result_ && music_) music_(MusicCue::title, 0);
    result_=result;
    if (result==2) player_.stop();
    if (hud_ && !hud_->result) hud_->finish(result);
    if (result) session_.player.health=result==1 ? 0xffff : 0;
}
void PlaySimulation::submit(std::vector<HudCommand> commands) {
    if (hud_) {
        hud_->submit(std::move(commands));
        if (modern_ && modal()) {
            interacting_ = pinned_ = false;
            clear_controls();
        }
        if (hud_->result) finish(*hud_->result);
    } else {
        for (const auto& command : commands) {
            if (command.op == HudOpcode::finish) finish(command.args[0]);
            if (level_.onSound && (command.op == HudOpcode::effect || command.op == HudOpcode::speech ||
                                   command.op == HudOpcode::conversation))
                level_.onSound(command.sound());
        }
    }
}
bool PlaySimulation::ready_to_load() {
    const auto next=level_.requested_level();
    if (!next || result_ || session_.player.dead()) return false;
    if (!transitionStarted_) {
        auto commands=level_.take_hud_commands();
        // 6BE0h fades the outgoing palette before the loader or the 147Bh films.
        if (levelFades_ || *next==4) commands.push_back({HudOpcode::transitionFade,{},0,{}});
        if (*next==4) {
            commands.push_back({HudOpcode::movie,{0x3441,20},0,{}});
            commands.push_back({HudOpcode::movie,{0x3941,120},0,{}});
        }
        submit(std::move(commands));
        transitionStarted_=true;
    }
    return !modal();
}
void PlaySimulation::advance(std::uint64_t now) {
    log_time(SessionEvent::Kind::advance,now);
    if ((result_ && !modal()) || ready_to_load()) return;
    // One IRQ per paced image or four per game update. Stop before
    // consuming the next tick until the outgoing image has been seen.
    constexpr std::uint64_t nanosecondsPerSecond = 1000000000;
    clock_.run(now, nanosecondsPerSecond, [&]() -> std::uint16_t {
        if (!hud_ || !hud_->campaign.display_paced()) return 4u;
        return hud_->campaign.frame_pending() ? 0u : 1u;
    },[&](std::uint16_t ticks){return update(ticks);});
}

CameraPose PlaySimulation::visual_pose() const {
    auto current=pose();
    if (modal() || game_result() || level_.requested_level()) return current;
    // Keep the instantaneous device delta on both ends of the interval.
    // Sampling a copy leaves the input stream and journal untouched.
    auto pending=turn_;
    const int yaw=camera_active() ? pending.take() : 0;
    if (previousView_) {
        const double phase=std::min(1.,(clock_.pending()+clock_.tickFraction())/4.);
        const auto from=*previousView_;
        current.x=std::uint32_t(std::llround(from.x+(double(current.x)-from.x)*phase));
        current.y=std::uint32_t(std::llround(from.y+(double(current.y)-from.y)*phase));
        const int delta=((current.heading-from.heading+6144)&4095)-2048;
        current.heading=std::uint16_t((from.heading+std::lround(delta*phase))&4095);
    }
    current.heading=std::uint16_t((current.heading+yaw)&4095);
    return current;
}

bool PlaySimulation::update(std::uint16_t ticks) {
    previousView_.reset();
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
    const bool infrared = session_.player.infrared_active();
    session_.player.begin_view();
    if (level_.onSound && infrared != session_.player.infrared_active())
        level_.onSound(infrared ? Sound::warning('1','2') : Sound::warning('0','7'));
    if (level_.sample_animations(pose(), cellAnimations_ ? &session_.random : nullptr))
        itemAnimationTicks_ += Level::animation_interval;
    level_.accrue_animation_ticks(ticks);
    level_.advance_countdown(ticks);
    session_.weapons.advance(ticks);
    sonar.update(level_,pose(),session_.player,session_.random,sonarVisibility);
    if (hud_) hud_->advance_instruments(ticks,level_,pose());
    map_keys();
    const auto mouseTurn=turn_.take();
    level_.initialize_script(player_.pose());
    apply_reposition();
    level_.update_use(ticks,!contextual() && keys_[SDL_SCANCODE_SPACE],targets_,player_.pose());
    const bool repositioned=apply_reposition();
    if (level_.requested_level()) return false;
    elapsedTicks_ += ticks;
    level_.projectiles.advance_clock(ticks);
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
    const bool alternate = player_.right_hand_moves();
    if (!repositioned) {
        previousView_=pose();
        if (camera_active()) previousView_->heading=(previousView_->heading+mouseTurn)&4095;
    }
    player_.update(repositioned ? MotionInput{} : motion(mouseTurn),ticks,level_,camera_,
                   [this](CameraPose p){ return level_.update_cell(p); });
    if (alternate != player_.right_hand_moves() && level_.onSound) {
        const unsigned x = pose().x >> 16, y = pose().y >> 16;
        if (x < 128 && y < 128 && !level_.attribute(x, y, 4)) {
            constexpr char digits[] = "0123456789ABCDEF";
            const auto floor = level_.attribute(x, y, 3);
            level_.onSound({sound_key(digits[floor >> 4], digits[floor & 15]), 0xd4, SoundKind::step});
        }
    }
    apply_reposition();
    if (level_.requested_level()) return false;

    update_actors_and_scripts(ticks);
    if (result_) return false;
    if (modal()) return true;
    return update_environment(ticks);
}

void PlaySimulation::update_actors_and_scripts(std::uint16_t ticks) {
    const auto pose = player_.pose();
    const PlayerHitHandler damage=[this](std::int8_t power) {
        const auto lost=session_.player.take_hit(power,session_.random,session_.inventory);
        for (unsigned i=0;i<lost;++i) submit({{HudOpcode::message,{},0x400,items_.ecmDestroyed}});
    };
    const PlayerHitHandler hitPlayer=[this,&damage](std::int8_t power) {
        if (level_.onSound && !session_.player.damageSuppressed && (!hud_ || hud_->state.mode != HudMode::attack))
            level_.onSound(Sound::warning('1','1'));
        damage(power);
        if (hud_ && !session_.player.damageSuppressed && hud_->state.mode!=HudMode::weapons &&
            hud_->state.mode!=HudMode::inventory && hud_->state.mode!=HudMode::attack)
            hud_->select(HudMode::attack);
    };
    level_.update_actors({pose,ticks,session_.player.difficulty(),session_.player.ecm_intervals()!=0,
                          actors_,session_.random,session_.actorHeadingRandom,hitPlayer});
    level_.projectiles.advance(level_,ticks,pose,hitPlayer);
    level_.play_door_closures(pose);
    if (session_.player.environment_due(ticks)) {
        // 7E56h enters F0E4h after the normal attack warning and panel switch.
        level_.sample_scenario(pose,damage);
    }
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
    previousView_.reset();
    player_.reposition(*destination);
    targets_={};
    sight_={};
    return true;
}

void PlaySimulation::pickup_message(unsigned id, unsigned duration) {
    if (!hud_) return;
    submit({{HudOpcode::message,{},duration,items_.pickup_text(id)}});
}

Interaction PlaySimulation::interaction(const UseTargets& targets) {
    if (!camera_active() || !contextual() || modal() || result_ || level_.requested_level())
        return Interaction::none;
    if (targets.speaker && level_.can_talk(*targets.speaker, pose())) {
        UseTargets actor;
        actor.eventId = *targets.speaker & 255;
        const auto speech = level_.preview(ScriptEvent::object, pose(), actor);
        if (speech != Interaction::none) return speech;
    }
    // A centred closed leaf owns the use even when locked. Never reach through it.
    if (targets.door && level_.doors.state(*targets.door) == 0u)
        return level_.doors.permitted(*targets.door) ? Interaction::open : Interaction::none;
    const bool space = session_.inventory.count(Inventory::empty) != 0;
    const bool targeted = targets.wall || !targets.centeredCells.empty() || !targets.centeredPanels.empty();
    // +14h may be a pure cell test (009) or require a specific face (001).
    if (space && !level_.ground_objects().empty() &&
        level_.preview(ScriptEvent::pickupHint, pose(), targets) == Interaction::pickup)
        return Interaction::pickup;
    if (targeted) {
        const auto use = level_.preview(ScriptEvent::use, pose(), targets);
        if (use != Interaction::none) return use;
    }
    if (space && ground_candidate(true) != level_.ground_objects().end()) return Interaction::pickup;
    return Interaction::none;
}

void PlaySimulation::interact() {
    if (refreshTargets) targets_ = refreshTargets();
    switch (interaction(targets_)) {
    case Interaction::talk: talk(targets_.speaker); break;
    case Interaction::pickup: pickup(); break;
    case Interaction::open: case Interaction::activate: case Interaction::use:
        level_.update_use(0, true, targets_, pose());
        apply_reposition();
        submit(level_.take_hud_commands());
        break;
    case Interaction::none: break;
    }
}

void PlaySimulation::talk(std::optional<unsigned> speaker) {
    if (result_ || modal() || level_.requested_level()) return;
    if (auto id = speaker ? speaker : level_.nearby_speaker(pose())) {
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
    const auto it = ground_candidate(true);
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
        if (level_.onSound) level_.onSound({sound_key('S','7'), 0xff});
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

std::vector<GroundObject>::iterator PlaySimulation::ground_candidate(bool manual) {
    const auto here=pose();
    auto& ground=level_.ground_objects();
    return std::find_if(ground.begin(),ground.end(),[&](const GroundObject& object){
        if (!same_cell(object, here)) return false;
        const auto& item = items_.items.at(object.id());
        return item.admitted && (!manual || !item.automatic);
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

void PlaySimulation::prepare_shortcuts(const Bindings* bindings) {
    if (!hud_) return;
    auto& hints = hud_->state.shortcuts;
    if (!bindings) {
        hints = {};
        return;
    }
    const bool modern = bindings->is_modern();
    const std::array<std::size_t, HudShortcuts::count> rows{
        modern ? 48u : 3u, 17, 34, 33, modern ? 36u : 1u, 37, 71, 72, 12, 18, 49};
    hints.modern = modern;
    hints.active = interacting_;
    hints.pinned = pinned();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto row = rows[i];
        const int key = row < bindings->count() ? bindings->code(row) : 0;
        if (key == hints.codes[i]) continue;
        hints.codes[i] = key;
        hints.names[i] = key ? bindings->name(row) : "";
    }
}

void PlaySimulation::prepare_item_readouts(const UseTargets& targets) {
    if (!hud_) return;
    auto& state=hud_->state;
    const auto it=ground_candidate();
    const bool space=session_.inventory.count(Inventory::empty)!=0;
    if (state.shortcuts.modern) {
        switch (interaction(targets)) {
        case Interaction::open: state.shortcuts.action = "Open"; break;
        case Interaction::talk: state.shortcuts.action = "Talk"; break;
        case Interaction::pickup: state.shortcuts.action = "Pick up"; break;
        case Interaction::activate: state.shortcuts.action = "Activate"; break;
        case Interaction::use: state.shortcuts.action = "Use"; break;
        case Interaction::none: state.shortcuts.action.clear(); break;
        }
    }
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

void PlaySimulation::attach_audio(SoundSink sink, MusicSink music) {
    music_ = std::move(music);
    if (music_) music_(MusicCue::level, level_.number());
    session_.player.onSound = std::move(sink);
    level_.bind_sounds(actors_, session_.player.onSound);
    if (hud_) hud_->campaign.onSound = level_.onSound;
}

void PlaySimulation::attach_hud(HudSession& hud, bool levelFades) {
    levelFades_ = levelFades;
    hud.campaign.onSound = level_.onSound;
    hud_=&hud;
    hud.show_cursor(!camera_active());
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
    if (!keys_[SDL_SCANCODE_TAB]) hud_->repeat_pan(pose());
    if (!keys_[SDL_SCANCODE_TAB] && !(contextual() && interacting_)) return;
    for (const auto& pan : panKeys) {
        if (keys_[pan.key] && !(keys_[SDL_SCANCODE_R] && vertical(pan.key)))
            hud_->map_action(pan.action, pose());
    }
}

MotionInput PlaySimulation::motion(int mouseTurn) const {
    MotionInput input;
    if (contextual() && interacting_) return input;
    input.mouseTurn=mouseTurn;
    input.turnLeft=keys_[SDL_SCANCODE_LEFT];
    input.turnRight=keys_[SDL_SCANCODE_RIGHT];
    input.strafeLeft=keys_[SDL_SCANCODE_A];
    input.strafeRight=keys_[SDL_SCANCODE_D];
    input.strafe=keys_.any({SDL_SCANCODE_LALT,SDL_SCANCODE_RALT});
    input.fast=keys_.any({SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT});
    const bool map=hud_ && hud_->state.mode==HudMode::automap;
    const bool radius=map && !contextual() && keys_[SDL_SCANCODE_R];
    input.forward=keys_.any({SDL_SCANCODE_W,SDL_SCANCODE_UP}) && !radius;
    input.backward=keys_.any({SDL_SCANCODE_S,SDL_SCANCODE_DOWN}) && !radius;
    if (!hud_) return input;
    if ((hud_->state.mode==HudMode::systems || hud_->state.mode==HudMode::inventory ||
         hud_->state.mode==HudMode::weapons) && keys_[SDL_SCANCODE_TAB]) input.forward=input.backward=false;
    if (map && keys_[SDL_SCANCODE_TAB]) {
        input.turnLeft=input.turnRight=input.forward=input.backward=false;
        input.strafeLeft=input.strafeRight=false;
    }
    if (!hud_->dragging() || modern_) return input;
    const auto point=*hud_->state.cursor;
    const auto r=hud_->movement_region(legacyReplay_);
    if (r==0 || r==4 || r==5) input.visorSpeed=(point[1]-91)*138;
    if (r==2) input.visorSpeed=(point[1]-130)*140;
    if (r==1) input.visorStrafe=(point[0]-223)*182;
    if (r==3) input.visorStrafe=(point[0]-97)*177;
    if (r==4 || r==6) input.visorTurn=(97-point[0])*15;
    if (r==5 || r==7) input.visorTurn=(223-point[0])*16;
    return input;
}

void PlaySimulation::button(unsigned event) {
    if (journal_) journal_->append({SessionEvent::Kind::button,0,int(event)});
    if (hud_ && !result_) hud_->button(event,pose(),[&]{
        level_.use_from_pointer(targets_,pose());
        apply_reposition();
        submit(level_.take_hud_commands());
    });
}
void PlaySimulation::pointer(float dx,float dy) {
    if (journal_) {
        SessionEvent event{SessionEvent::Kind::pointer};
        static_assert(sizeof(float) == 4 && sizeof(int) == 4);
        std::memcpy(&event.a,&dx,4);
        std::memcpy(&event.b,&dy,4);
        journal_->append(event);
    }
    if (result_) return;
    if (camera_active() && modal()) return;
    if (hud_ && !camera_active()) hud_->move(dx,dy); else mouse(dx);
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
    if (!hud_ || modal() || result_ || interacting_) return;
    // 3014h tests the active instrument before touching the sight or reserves.
    if (mode() != HudMode::attack && rules_ != Rules::unrestricted) return;
    if (session_.weapons.selected()<5 && session_.player.condition(SuitSystem::radar)<=0x4000)
        sight_.column=128;
    const auto id = session_.weapons.selected();
    const auto supply = session_.weapons.catalog[id].supply;
    const auto before = session_.weapons.charge(supply, session_.player);
    if (!level_.projectiles.fire(session_.weapons,session_.player,session_.random,camera_,pose(),sight_)) return;
    if (level_.onSound) {
        if (before >= 0x4000 && session_.weapons.charge(supply, session_.player) < 0x4000)
            level_.onSound(Sound::warning('1','3'));
        level_.onSound(Sound::gun(id));
    }
    level_.alert_actors(pose());
}

void PlaySimulation::enable_weapon_replay() {
    weaponReplay_=true;
    for (unsigned id : {0u, 2u, 3u})
        for (int pickup=0;pickup<4;++pickup) session_.weapons.collect_ammo(items_.items[id]);
    if (hud_) hud_->select(HudMode::attack);
}

void PlaySimulation::key(SDL_Scancode code,bool down) {
    if (journal_) journal_->append({SessionEvent::Kind::key,0,int(code),int(down)});
    if (code == SDL_SCANCODE_F10) {
        if (music_ && down && !volumeKey_) music_(MusicCue::volume, 0);
        volumeKey_ = down;
        return;
    }
    if (modal() && down) {
        hud_->dismiss();
        return;
    }
    if (result_ || level_.requested_level()) return;
    if (contextual() && code == SDL_SCANCODE_SPACE) {
        const bool held = keys_[code];
        keys_.update(code, down, false);
        if (down && !held && !interacting_) interact();
        return;
    }
    if (contextual() && interacting_ && (code == SDL_SCANCODE_LCTRL || code == SDL_SCANCODE_RCTRL)) {
        // Both buttons can operate panel regions. Only a paired release is delivered.
        if (keys_[code] != down) {
            keys_.update(code, down, false);
            const auto before = mode();
            hud_->button(down ? 2 : 130, pose());
            if (mode() != before) release_navigation();
        }
        return;
    }
    if (code==SDL_SCANCODE_LCTRL || code==SDL_SCANCODE_RCTRL) {
        const bool held = keys_.any({SDL_SCANCODE_LCTRL,SDL_SCANCODE_RCTRL});
        keys_.update(code,down,false);
        if (interacting_) {
            // Both fire bindings act as a single instrument button. A release
            // left over from camera mode must not activate a panel.
            const bool active = keys_.any({SDL_SCANCODE_LCTRL,SDL_SCANCODE_RCTRL});
            if (held != active) hud_->button(active ? 2 : 130, pose());
        } else if (down && !held) fire();
        return;
    }
    if (down && code==SDL_SCANCODE_F8 && weaponReplay_ && hud_) {
        session_.weapons.consume_for_attack(hud_->state.mode==HudMode::attack,4,4,session_.player,session_.random);
        return;
    }
    if (contextual() && interacting_ && down && code == SDL_SCANCODE_K) {
        hud_->compact();
        return;
    }
    if (down && code==SDL_SCANCODE_T) { talk(); return; }
    if (down && code==SDL_SCANCODE_P) { pickup(); return; }
    if (rules_ != Rules::current && down) {
        if (code == SDL_SCANCODE_G) { drop_selected(); return; }
        if (code == SDL_SCANCODE_U) { use_selected(); return; }
    }
    // Update the modifiers first. A panel may consume D or S before movement sees it.
    const bool modifier = code == SDL_SCANCODE_TAB || code == SDL_SCANCODE_R;
    if (hud_) {
        if (modifier) keys_.update(code, down, false);
        if (down && hud_key(code)) return;
    }
    if (!modifier) keys_.update(code, down, false);
}

void PlaySimulation::release_navigation() {
    for (auto key : {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_R})
        keys_.update(key, false, false);
    hud_->focus_lost();
}

bool PlaySimulation::hud_key(SDL_Scancode code) {
    const auto before = mode();
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F7) {
        const auto mode = static_cast<HudMode>(code - SDL_SCANCODE_F1);
        if (mode != hud_->state.mode && level_.onSound)
            level_.onSound(Sound::warning('0', char('0' + code - SDL_SCANCODE_F1)));
        hud_->select(mode);
    }
    switch (code) {
    case SDL_SCANCODE_PAGEUP: hud_->contrast(5); break;
    case SDL_SCANCODE_PAGEDOWN: hud_->contrast(-5); break;
    case SDL_SCANCODE_INSERT: hud_->cycle_mode(1); break;
    case SDL_SCANCODE_DELETE: hud_->cycle_mode(-1); break;
    case SDL_SCANCODE_F9: hud_->previous_message(); break;
    default: break;
    }

    if (contextual() && interacting_ && before != mode()) release_navigation();
    // DOS cycles weapons and inventory forward with Tab+Up, systems with
    // Tab+Down. MODERN follows the visible order in all three lists.
    int step = 0;
    if (contextual() && interacting_) {
        if (code == SDL_SCANCODE_LEFT || code == SDL_SCANCODE_UP) step = -1;
        if (code == SDL_SCANCODE_RIGHT || code == SDL_SCANCODE_DOWN) step = 1;
    } else if (keys_[SDL_SCANCODE_TAB] && vertical(code)) {
        step = code == SDL_SCANCODE_UP ? 1 : -1;
        if (mode() == HudMode::systems) step = -step;
    }
    switch (hud_->state.mode) {
    case HudMode::weapons:
        if (step) session_.weapons.cycle(step);
        [[fallthrough]];
    case HudMode::attack:
        if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_7) {
            session_.weapons.select(code - SDL_SCANCODE_1);
        }
        break;
    case HudMode::inventory:
        if (code == (modern_ ? SDL_SCANCODE_G : SDL_SCANCODE_D)) {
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
        if (step > 0) session_.inventory.next();
        if (step < 0) session_.inventory.previous();
        break;
    case HudMode::systems: {
        auto& selected = hud_->state.selectedSystem;
        if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_8) selected = code - SDL_SCANCODE_1;
        if (step < 0) selected = (selected + 7) % 8;
        if (step > 0) selected = (selected + 1) % 8;
        break;
    }
    case HudMode::automap: return map_key(code);
    default: break;
    }
    return false;
}

bool PlaySimulation::map_key(SDL_Scancode code) {
    if (contextual() && interacting_ && !(vertical(code) && keys_[SDL_SCANCODE_R])) {
        // A short tap must pan even when the release precedes the next PIT step.
        for (const auto& pan : panKeys)
            if (code == pan.key) hud_->map_action(pan.action, pose());
    }
    switch (code) {
    case SDL_SCANCODE_KP_PLUS: hud_->map_action(HudAction::radius, pose()); return true;
    case SDL_SCANCODE_KP_MINUS: sonar.adjust(-1); return true;
    case SDL_SCANCODE_M: hud_->map_action(HudAction::mark, pose()); break;
    case SDL_SCANCODE_C: hud_->map_action(HudAction::clear, pose()); break;
    case SDL_SCANCODE_HOME:
    case SDL_SCANCODE_KP_7: hud_->map_action(HudAction::centre, pose()); break;
    case SDL_SCANCODE_S:
    case SDL_SCANCODE_X:
        if (modern_ != (code == SDL_SCANCODE_X)) break;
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
    level_.bind_sounds(actors_, session_.player.onSound);
}

void PlaySimulation::enter_level(std::uint64_t now) {
    log_time(SessionEvent::Kind::transition,now,int(level_.number()));
    transitionStarted_=false;
    infraredRelease_ = false;
    sight_={};
    keys_.update(SDL_SCANCODE_LCTRL,false,false);
    keys_.update(SDL_SCANCODE_RCTRL,false,false);
    if (modern_) {
        interacting_ = pinned_ = false;
        clear_controls();
    }
    previousView_.reset();
    clock_.rebase(now);
    targets_={};
    player_.arrive(level_.start_pose());
    bind_session();
    if (music_) music_(MusicCue::level, level_.number());
    if (hud_) {
        hud_->change_level();
        if (levelFades_ && level_.number() != 4) hud_->campaign.reveal();
    }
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

namespace {
InputResult dispatch_control(PlaySimulation& simulation, int physical, bool down, const Bindings* bindings) {
    const bool modern = bindings && bindings->is_modern();
    const bool panel = modern && simulation.cursor_active();
    int action = panel ? bindings->instrument(physical, simulation.mode()) :
                         bindings ? bindings->action(physical) : physical;
    if (modern && !simulation.modal()) {
        if (action == SDL_SCANCODE_TAB) {
            if (down) simulation.controls(true, !simulation.pinned(), !simulation.pinned());
            return InputResult::ready;
        }
        if (action == Bindings::mouse(SDL_BUTTON_RIGHT)) {
            if (!simulation.pinned()) {
                simulation.controls(true, down);
                return InputResult::ready;
            }
            action = SDL_SCANCODE_RCTRL;
        }
        if (action == SDL_SCANCODE_UNKNOWN) return InputResult::ready;
    }
    const bool pointer = physical > SDL_SCANCODE_COUNT;
    if (action == SDL_SCANCODE_UNKNOWN && pointer) return InputResult::ready;
    if (action == Bindings::mouse(SDL_BUTTON_LEFT) || action == Bindings::mouse(SDL_BUTTON_RIGHT)) {
        const unsigned button = action == Bindings::mouse(SDL_BUTTON_LEFT) ? 1u : 2u;
        if (!pointer && simulation.modal() && down) simulation.key(SDL_SCANCODE_UNKNOWN, true);
        else if (bindings && bindings->is_modern()) simulation.controls(true, down);
        else simulation.button(down ? button : 128u + button);
    } else if (action < SDL_SCANCODE_COUNT) {
        if (bindings && down && !simulation.modal()) {
            if (action == SDL_SCANCODE_ESCAPE) return InputResult::menu;
            if (action == SDL_SCANCODE_BACKSPACE) return InputResult::pause;
        }
        simulation.key(static_cast<SDL_Scancode>(action), down);
    }
    return InputResult::ready;
}
}

InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation,
                              bool poseTour, float scaleX, float scaleY, const Bindings* bindings,
                              float sensitivity, bool* showProfile) {
    using vortex::input::PumpStatus;
    InputResult result = InputResult::ready;
    simulation.controls(bindings && bindings->is_modern(), simulation.cursor_active(), simulation.pinned());
    vortex::input::TimedControls controls;
    controls.scaleX = sensitivity;
    controls.scaleY = sensitivity;
    controls.closeAnyWindow = true;
    // TimedControls can stop dispatch on a key. For a mouse-bound menu or
    // pause, also gate the tail of this pump at the button's timestamp.
    controls.advance = [&](Uint64 now) {
        if (result == InputResult::ready) simulation.advance(now);
    };
    controls.reset = [&](Uint64 now) { simulation.reset(now); };
    if (!bindings) {
        controls.intercept = [&](const SDL_KeyboardEvent& event) {
            return event.type == SDL_EVENT_KEY_DOWN && event.scancode == SDL_SCANCODE_ESCAPE &&
                   !simulation.modal();
        };
        controls.acceptRepeat = [&] { return simulation.modal(); };
    }
    controls.key = [&](SDL_Scancode key, bool down) {
        if (result != InputResult::ready) return false;
        if (showProfile && !poseTour && key == SDL_SCANCODE_F12) {
            if (down) *showProfile = !*showProfile;
            return true;
        }
        if (poseTour && down && key == SDL_SCANCODE_F12 && !simulation.modal() && !simulation.game_result()) {
            result = InputResult::next_pose;
        } else {
            result = dispatch_control(simulation, key, down, bindings);
        }
        return result == InputResult::ready;
    };
    controls.motion = [&](float dx, float dy) {
        if (result != InputResult::ready) return;
        // A button in this same pump may have switched from camera to HUD.
        // Keep relative yaw in device units and scale only cursor motion.
        if (simulation.camera_active()) {
            if (dx && !simulation.modal()) simulation.pointer(dx, 0);
        } else simulation.pointer(dx * scaleX, dy * scaleY);
    };
    controls.button = [&](Uint8 button, bool down) {
        if (result == InputResult::ready)
            result = dispatch_control(simulation, Bindings::mouse(button), down, bindings);
    };
    switch (input.pumpTimed(controls)) {
        case PumpStatus::quit: return InputResult::quit;
        case PumpStatus::stopped: return result;
        case PumpStatus::failed: return InputResult::capture_failed;
        case PumpStatus::waiting: SDL_Delay(8); break;
        case PumpStatus::ready: break;
    }
    return result;
}
}
