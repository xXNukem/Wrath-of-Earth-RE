#include "world/level.h"
#include <algorithm>
#include <vortex/core/rational_time.h>
#include <cstdlib>
namespace woe {
Level Level::load(RscArchive& archive,unsigned number,std::uint64_t librarySize, std::shared_ptr<ScenarioState> session) {
    Level level(LevelData::load(archive,number,librarySize),
                session ? std::move(session) : std::make_shared<ScenarioState>());
    level.exploration_.resize(128*128);
    for (unsigned y=0;y<128;++y) for (unsigned x=0;x<128;++x)
        level.exploration_[128*y+x]=level.LevelData::attribute(x,y,6);
    level.occupants_.assign(128 * 128, -1);
    for (std::size_t i = 0; i < level.instances().entities.size(); ++i) {
        const auto& record = level.instances().entities[i];
        const unsigned x = record.cell_x(), y = record.cell_y();
        if (record.state() < 4 && x < 128 && y < 128)
            level.occupants_[y * 128 + x] = static_cast<int>(i);
    }
    return level;
}

// 2D6Bh adds CL to the native byte counters. D860h samples them at the
// beginning of the next simulation pass, before the next player/actor decisions.
void Level::accrue_animation_ticks(std::uint16_t elapsed) {
    actorCycleTicks_+=static_cast<std::uint8_t>(elapsed);
    doors.ticks_+=static_cast<std::uint8_t>(elapsed);
}

void Level::sample_animations(CameraPose player) {
    const bool cycle=vortex::consumeSampleInterval(actorCycleTicks_,60);
    const bool action=doors.sample_phase(player.x>>16,player.y>>16);
    if (!cycle && !action) return;
    for (auto& actor:instances_.entities) actor.advance_animation(cycle,action);
}

std::uint8_t Level::attribute(unsigned x, unsigned y, unsigned plane) const {
    if (plane==6 && x<128 && y<128) return exploration_[128*y+x];
    const auto stored = script_ && (plane == 3 || plane == 9)
        ? script_->attribute(x, y, plane) : LevelData::attribute(x, y, plane);
    return plane == 9 ? doors.passage(x, y, stored) : stored;
}

void Level::reveal(unsigned x,unsigned y) {
    auto& cell=exploration_.at(128*y+x);
    const auto mapped=std::uint8_t((cell&1) | ((attribute(x,y,4)+1)<<1));
    if (mapped!=cell) { cell=mapped; ++explorationRevision_; }
}

bool Level::publish(ScriptEffects effects) {
    if (effects.reposition) reposition_=effects.reposition;
    if (effects.nextLevel) requestedLevel_ = number() + 1;
    for (auto& command:effects.hud) hudCommands_.push_back(std::move(command));
    return effects.handledUse;
}

ScriptEffects Level::execute(ScriptEvent event, CameraPose pose, const UseTargets& targets) {
    return script_->run(event,targets,pose,*this,doors.panels_,*session_,items_ ? &*items_ : nullptr);
}

void Level::initialize_script(CameraPose pose) {
    if (script_) return;
    session_->showCountdown=0;
    script_.emplace(*this);
    try { publish(execute(ScriptEvent::initialize,pose)); }
    catch (...) { script_.reset(); throw; }
}

void Level::item_event(ScriptEvent event, unsigned id, CameraPose pose, UseTargets targets) {
    initialize_script(pose);
    if (event!=ScriptEvent::itemUse) targets.wall.reset();
    targets.eventId = id;
    publish(execute(event,pose,targets));
}

bool Level::pickup_hint(CameraPose pose,const UseTargets& targets) {
    initialize_script(pose);
    publish(execute(ScriptEvent::pickupHint,pose,targets));
    return session_->pickupHint!=0;
}

bool Level::update_cell(CameraPose pose) {
    if (requestedLevel_) return false;
    initialize_script(pose);
    const unsigned cell = (pose.x >> 16) | ((pose.y >> 16) << 8);
    if (lastCell_ == cell) return true;
    lastCell_ = cell;
    publish(execute(ScriptEvent::enterCell,pose));
    return !requestedLevel_ && !reposition_;
}

bool Level::update_interaction(unsigned ticks, bool use, const UseTargets& targets) {
    const auto pose=start_pose();
    update_periodic(ticks,pose);
    return update_use(ticks,use,targets,pose);
}

void Level::advance_countdown(unsigned ticks) {
    // 1704h: minute, second and fractional PIT bytes at V[509..511].
    auto& v=session_->variables;
    while (ticks && (v[509] || v[510] || v[511])) {
        const auto step=std::min(ticks,255u);
        if (v[511]<step) {
            if (v[510]) --v[510];
            else if (v[509]) { --v[509]; v[510]=59; }
            else { v[511]=0; return; }
        }
        v[511]=std::uint8_t(v[511]-step);
        ticks-=step;
    }
}

void Level::update_periodic(unsigned ticks, CameraPose pose) {
    if (requestedLevel_) return;
    initialize_script(pose);
    scriptTicks_ += ticks;
    if (!requestedLevel_ && scriptTicks_ >= 0x40) {
        publish(execute(ScriptEvent::periodic,pose));
        scriptTicks_ = 0;
    }
}

bool Level::update_use(unsigned ticks, bool use, const UseTargets& targets, CameraPose pose) {
    if (requestedLevel_) return false;
    initialize_script(pose);
    useWait_ -= std::min(ticks,useWait_);
    return use && !requestedLevel_ && interact(targets,true,pose);
}
bool Level::use_from_pointer(const UseTargets& targets, CameraPose pose) {
    initialize_script(pose);
    return script_ && !requestedLevel_ && interact(targets,false,pose);
}
bool Level::interact(const UseTargets& targets,bool keyboard, CameraPose pose) {
    if (targets.door && doors.state(*targets.door) == 0u) {
        // A locked leaf consumes the use, but only an opening starts the gesture.
        if (doors.use(*targets.door)) hudCommands_.push_back({HudOpcode::useHand});
        return true;
    }
    if (keyboard && useWait_) return false;
    auto effects = execute(ScriptEvent::use, pose, targets);
    if (keyboard) useWait_ = 0x100;
    return publish(std::move(effects));
}

std::optional<unsigned> Level::nearby_speaker(CameraPose pose) const {
    // E1F8h/E56Ah: the last eligible record in the inclusive 13332h square wins.
    std::optional<unsigned> speaker;
    const auto& entities=instances().entities;
    for (unsigned i=0;i<entities.size();++i) {
        const auto& e=entities[i];
        if (e.dispatch()>1 || (e.flags()&0xc0)!=0x80) continue;
        if (std::abs(std::int64_t(e.x())-pose.x)<=0x9999 && std::abs(std::int64_t(e.y())-pose.y)<=0x9999)
            speaker=i;
    }
    return speaker;
}

bool Level::occupied(std::int64_t x, std::int64_t y) const {
    return occupied(x,y,0x6800,-1);
}

bool Level::occupied(std::int64_t x,std::int64_t y,int radius,int vacatedCell) const {
    return find_occupant(x,y,radius,vacatedCell,false,{}).has_value();
}

std::optional<unsigned> Level::projectile_occupant(std::int64_t x,std::int64_t y,std::optional<unsigned> owner) const {
    return find_occupant(x,y,0x6800,-1,true,owner);
}

std::optional<unsigned> Level::find_occupant(std::int64_t x,std::int64_t y,int radius,int vacatedCell,
                                              bool projectile,std::optional<unsigned> owner) const {
    constexpr int extent = 128 << 16;
    if (x < 0 || y < 0 || x >= extent || y >= extent) return {};
    const int cx = static_cast<int>(x >> 16), cy = static_cast<int>(y >> 16);
    if (vacatedCell>=0 && cy*128+cx!=vacatedCell && occupants_[cy*128+cx]>=0) return occupants_[cy*128+cx];
    for (int row = std::max(0, cy - 1); row <= std::min(127, cy + 1); ++row) {
        for (int col = std::max(0, cx - 1); col <= std::min(127, cx + 1); ++col) {
            const int cell=row*128+col;
            if (cell==vacatedCell) continue;
            const int index=occupants_[cell];
            if (index < 0) continue;
            const auto& entity = instances().entities[index];
            if (projectile && (owner==unsigned(index) || entity.dispatch()==4)) continue;
            if (std::abs(x - entity.x()) <= radius && std::abs(y - entity.y()) <= radius)
                return index;
        }
    }
    return {};
}

}
