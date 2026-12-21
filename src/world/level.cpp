#include "world/level.h"
#include "resources/actor_catalog.h"
#include "resources/combat_lighting.h"
#include "resources/dos_data.h"
#include "resources/game_random.h"
#include "resources/sound.h"

#include <vortex/core/geometry/grid_contact.h>
#include <vortex/core/graphics/indexed_light_grid.h>
#include <vortex/core/rational_time.h>
#include <vortex/world/actor_motion.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

namespace woe {
namespace {
constexpr unsigned armed_mine = 0x1b;
constexpr unsigned last_mine_frame = 0x25;

bool active_mine(const GroundObject& object) {
    return object.deviceCounter && object.id() >= armed_mine && object.id() <= last_mine_frame;
}
}

Level Level::load(RscArchive& archive,unsigned number,std::uint64_t librarySize, std::shared_ptr<ScenarioState> session) {
    Level level(LevelData::load(archive,number,librarySize),
                session ? std::move(session) : std::make_shared<ScenarioState>());
    level.exploration_.resize(128*128);
    for (unsigned y=0;y<128;++y) for (unsigned x=0;x<128;++x)
        level.exploration_[128*y+x]=level.LevelData::attribute(x,y,6);
    level.occupants_.assign(128 * 128, -1);
    vortex::ActorGrid grid{128,128,1<<16,level.occupants_};
    for (std::size_t i = 0; i < level.instances().entities.size(); ++i) {
        const auto& record = level.instances().entities[i];
        const unsigned x = record.cell_x(), y = record.cell_y();
        if (record.state() < 4 && x < 128 && y < 128)
            grid.place(static_cast<int>(i),{},{int(x<<16),int(y<<16)});
    }
    return level;
}

// 2D6Bh adds CL to the native byte counters. D860h samples them at the
// beginning of the next simulation pass, before the next player/actor decisions.
void Level::accrue_animation_ticks(std::uint16_t elapsed) {
    if (soundTicks_ >= 0x100) soundTicks_ = 0; // 16EAh, before accumulating this pass.
    soundTicks_ += elapsed;
    actorCycleTicks_+=static_cast<std::uint8_t>(elapsed);
    doors.groups_.accrue(elapsed);
}

bool Level::sample_animations(CameraPose player, GameRandom* cellRandom) {
    const bool cycle=vortex::consumeSampleInterval(actorCycleTicks_, animation_interval);
    // D888h precedes the actor and door passes. File order fixes which
    // random byte each placement receives, even outside the camera.
    if (cycle && cellRandom) {
        for (auto& cell : instances_.cells)
            if (cell.animated()) cell.advance_animation(*cellRandom);
    }
    const bool action=doors.sample_phase(player.x>>16,player.y>>16);
    if (cycle || action)
        vortex::advanceSampledFrames(instances_.entities,[&](auto& actor){ return actor.animation_step(cycle,action); });
    advance_mines(player);
    return cycle;
}

// 87EDh samples before each axis and skips the source even when the
// smaller-X endpoint is the listener. Only the vertical loop adds its end.
std::optional<Sound> Level::positional(Sound sound, unsigned x, unsigned y, CameraPose player) const {
    int startX = int(player.x >> 16), startY = int(player.y >> 16);
    if (!sound.key || x >= 128 || y >= 128 || startX >= 128 || startY >= 128) return {};
    int endX = int(x), endY = int(y);
    if (startX > endX || (startX == endX && startY > endY)) {
        std::swap(startX, endX);
        std::swap(startY, endY);
    }
    unsigned cost = 0;
    const auto visit = [&](int cx, int cy) {
        if (cx == int(x) && cy == int(y)) return true;
        constexpr std::array<unsigned, 11> weights{1,4,20,10,10,1,1,1,10,10,10}; // FS:4BC3
        const unsigned kind = attribute(cx, cy, 9) >> 4;
        if (kind >= weights.size()) return false;
        cost += weights[kind];
        return cost <= 42;
    };
    if (!vortex::traceGridCells(startX, startY, endX, endY, vortex::AxisSample::before, visit))
        return {};
    if (startX == endX && !visit(endX, endY)) return {};
    const unsigned volume = cost <= 1 ? 3 : cost <= 7 ? 2 : cost <= 21 ? 1 : 0;
    sound.tag = std::uint8_t((sound.tag & 63) | (volume << 6));
    return sound;
}

void Level::play_at(Sound sound, unsigned x, unsigned y, CameraPose player) const {
    if (!onSound) return;
    if (const auto cue = positional(sound, x, y, player)) onSound(*cue);
}

void Level::death_sound(const EntitySpriteInstance& actor, CameraPose player) const {
    if (!onSound || !actorCatalog_) return;
    const auto& profile = actorCatalog_->profile(number(), actor.base());
    play_at({dos_data::word(profile.raw, 4), 0x3c}, actor.cell_x(), actor.cell_y(), player);
}

void Level::advance_mines(CameraPose player) {
    // DB81h follows both animation gates, even when neither clock expired.
    auto& ground = ground_objects();
    for (auto it = ground.begin(); it != ground.end();) {
        auto& mine = *it;
        if (!active_mine(mine)) {
            ++it;
            continue;
        }
        if (mine.id() == last_mine_frame) {
            it = ground.erase(it);
            continue;
        }

        // A script can move an object after loading. Never let a column
        // outside the grid alias the next row of the occupancy table.
        const unsigned x = mine.raw[1], y = mine.raw[2];
        const int occupant = x < 128 && y < 128 ? occupants_[128 * y + x] : -1;
        if (mine.id() == armed_mine) {
            if (occupant < 0) {
                ++it;
                continue;
            }
            projectiles.mine_flash(mine.x(), mine.y());
            instances_.entities[occupant].raw[0x15] = 0;
        } else if (mine.id() == 0x20 && occupant >= 0) {
            auto& actor = instances_.entities[occupant];
            death_sound(actor, player);
            actor.raw[15] = 4;
            actor.raw[17] = 0;
        }
        ++mine.raw[0];
        ++it;
    }
}

bool Level::device_ready(unsigned id) const {
    const auto& ground = ground_objects();
    const bool launcher = id == 0x18;
    const auto active = std::count_if(ground.begin(), ground.end(), [launcher](const GroundObject& object) {
        return launcher ? object.deviceCounter && object.id() == 0x19 : active_mine(object);
    });
    return active < (launcher ? 1 : 16);
}

std::optional<CameraPose> Level::sample_launcher() {
    for (auto& object:ground_objects()) {
        if (object.id()!=0x19 || !object.deviceCounter) continue;
        if (--object.deviceCounter) return {};
        object.raw[0]=0x1a;
        return CameraPose{unsigned(object.x()),unsigned(object.y()),0};
    }
    return {};
}

std::uint8_t Level::attribute(unsigned x, unsigned y, unsigned plane) const {
    if (plane==6 && x<128 && y<128) return exploration_[128*y+x];
    const auto stored = script_ && (plane == 3 || plane == 9)
        ? script_->attribute(x, y, plane) : LevelData::attribute(x, y, plane);
    return plane == 9 ? doors.passage(x, y, stored) : stored;
}

// N_NORM:04C9h prepares a working A0 plane before any ray or sprite is sampled.
void Level::prepare_lighting() const {
    if (!lighting_) return;
    const CombatLighting& lighting = *lighting_;
    const auto& shots = projectiles.records();
    projectileLight_.refresh(projectiles.revision(),decoded().data(),128,128,256,1,
        shots.rbegin(),shots.rend(),[](const auto& shot){ return std::pair{int(shot.x>>16),int(shot.y>>16)}; },
        [&](auto& center) {
            if (!lighting.illuminates(center)) return false;
            center=0;
            return true;
        },[&](auto cell){ return lighting.neighbour(cell); });
}

std::uint8_t Level::ambient_light(unsigned x,unsigned y) const {
    const auto light=attribute(x,y,0);
    return lighting_ ? lighting_->selector(light) : (light>=32 && light<48 ? light-16 : light);
}

std::uint8_t Level::scene_light(unsigned x,unsigned y) const {
    // The alternate trial uses the sixteen fixed palette selectors.
    if (!exposure_.pixels().empty())
        return std::uint8_t(16+(255-exposure_.sampleWorld(x+.5,y+.5))*15/255);
    if (!lighting_) return ambient_light(x,y);
    if (!projectileLight_.current(projectiles.revision())) prepare_lighting();
    return lighting_->selector(projectileLight_.sample(x,y,[&]{return attribute(x,y,0);}));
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

ScriptEffects Level::execute(ScriptEvent event, CameraPose pose, const UseTargets& targets, bool environmentSample) {
    return script_->run(event,targets,pose,*this,doors.panels_,*session_,
                        items_ ? &*items_ : nullptr,environmentSample);
}

void Level::initialize_script(CameraPose pose) {
    if (script_) return;
    script_.emplace(*this);
    // 568Ch resets these two bytes before the entry script. They precede
    // the interpreter's undo log, so a failed entry must restore them here.
    const auto countdown = std::exchange(session_->showCountdown, 0);
    const auto friendlyFire = std::exchange(session_->variables[512], 0);
    try {
        publish(execute(ScriptEvent::initialize, pose));
    } catch (...) {
        session_->showCountdown = countdown;
        session_->variables[512] = friendlyFire;
        script_.reset();
        throw;
    }
}

bool Level::projectile_hit(const AttackHit& hit,const Projectile& shot,CameraPose player,const PlayerHitHandler& hitPlayer) {
    if (!shot.owner) initialize_script(player);
    // E13Fh uses the last accepted position before F0ACh can request a warning.
    const auto impact = [&] {
        if (shot.impactSound) play_at({shot.impactSound, 0x32}, shot.x >> 16, shot.y >> 16, player);
    };
    if (hit.kind == AttackHitKind::player) impact();
    const bool killedActor=report_hit(hit,shot.power,hitPlayer);
    if (killedActor) {
        death_sound(actor(*hit.victim), player);
    } else if (hit.kind != AttackHitKind::player) {
        impact();
    }
    if (!shot.owner && !killedActor) {
        UseTargets targets;
        targets.projectileCell=std::array<unsigned,2>{shot.x>>16,shot.y>>16};
        publish(execute(ScriptEvent::projectile,player,targets));
    }
    return killedActor;
}

bool Level::damage_actor(unsigned ordinal,std::int8_t power,bool playerShot) {
    auto& actor=instances_.entities.at(ordinal);
    if (actor.state()>=4) return false;
    if (playerShot && actor.allied()) {
        session_->variables[512]=1;
        for (auto& other:instances_.entities)
            if (other.raw[0x0a]) other.raw[0x10]&=0x7f;
        // E032h leaves the pointer past the last actor in EBX. E040h subtracts BL.
        power = dos_data::signed_byte(static_cast<std::uint8_t>(0x5efce + instances_.actorEndOffset));
    }
    const auto vitality=actor.vitality();
    if (vitality!=0xff) {
        actor.raw[0x14]=static_cast<std::uint8_t>(vitality-power);
        // SUB/JLE compares the signed operands, including in the overflow case.
        if (dos_data::signed_byte(vitality) <= power) {
            const auto carried=actor.carried_item();
            if (carried<0xfe)
                instances_.ground.push_back({{std::uint8_t(carried&0x7f),actor.cell_x(),actor.cell_y()}});
            actor.raw[0x0f]=4;
            actor.raw[0x11]=0;
            return true;
        }
    }
    actor.raw[0x10]&=0xf3;
    actor.raw[0x1a]|=0x80;
    return false;
}

bool Level::report_hit(const AttackHit& hit,std::int8_t power,const PlayerHitHandler& hitPlayer) {
    const bool fatal=hit.kind==AttackHitKind::actor && damage_actor(hit.victim.value(),power,!hit.owner);
    if ((hit.kind==AttackHitKind::contact || hit.kind==AttackHitKind::player) && hitPlayer)
        hitPlayer(power);
    if (onAttackHit) onAttackHit(hit);
    return fatal;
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
    publish(execute(ScriptEvent::enterCell,pose));
    lastCell_ = cell;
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
    vortex::countdownDigits(v,509,{60,256},ticks);
}

const std::vector<TexturePatch>& Level::texture_patches() const {
    static const std::vector<TexturePatch> empty;
    return script_ ? script_->patches() : empty;
}

void Level::sample_scenario(CameraPose pose, const PlayerHitHandler& damage) {
    if (requestedLevel_) return;
    if (!damage) throw std::invalid_argument("Scenario sample requires a player damage handler");
    initialize_script(pose);
    auto effects=execute(ScriptEvent::periodic,pose,{},true);
    auto hits=std::move(effects.playerDamage);
    publish(std::move(effects));
    for (auto power:hits) damage(power);
}

void Level::update_periodic(unsigned ticks, CameraPose pose) {
    if (requestedLevel_) return;
    initialize_script(pose);
    scriptTicks_ += ticks;
    if (!requestedLevel_ && vortex::consumeSampleInterval(scriptTicks_,0x40))
        publish(execute(ScriptEvent::periodic,pose));
}

bool Level::update_use(unsigned ticks, bool use, const UseTargets& targets, CameraPose pose) {
    if (requestedLevel_) return false;
    initialize_script(pose);
    useWait_.advance(ticks);
    return use && !requestedLevel_ && interact(targets,true,pose);
}
bool Level::use_from_pointer(const UseTargets& targets, CameraPose pose) {
    initialize_script(pose);
    return script_ && !requestedLevel_ && interact(targets,false,pose);
}
bool Level::interact(const UseTargets& targets,bool keyboard, CameraPose pose) {
    if (targets.door && doors.state(*targets.door) == 0u) {
        // A locked leaf consumes the use, but only an opening starts the gesture.
        if (doors.use(*targets.door)) {
            play_at({door_sound(*targets.door, false), 0x16}, pose.x >> 16, pose.y >> 16, pose);
            hudCommands_.push_back({HudOpcode::useHand});
        }
        return true;
    }
    if (keyboard && !useWait_.expired()) return false;
    auto effects = execute(ScriptEvent::use, pose, targets);
    if (keyboard) useWait_.restart(0x100);
    return publish(std::move(effects));
}

Interaction Level::preview(ScriptEvent event,CameraPose pose,const UseTargets& targets) {
    if (!script_ || requestedLevel_ || (event==ScriptEvent::use && !useWait_.expired()))
        return Interaction::none;
    return script_->preview(event,targets,pose,*this,doors.panels_,*session_,items_ ? &*items_ : nullptr);
}

bool Level::can_talk(unsigned ordinal,CameraPose pose) const {
    if (ordinal>=instances().entities.size()) return false;
    const auto& e=instances().entities[ordinal];
    return e.dispatch()<=1 && (e.flags()&0xc0)==0x80 &&
           std::abs(std::int64_t(e.x())-pose.x)<=0x9999 && std::abs(std::int64_t(e.y())-pose.y)<=0x9999;
}

std::optional<unsigned> Level::nearby_speaker(CameraPose pose) const {
    // E1F8h/E56Ah: the last eligible record in the inclusive 13332h square wins.
    std::optional<unsigned> speaker;
    const auto& entities=instances().entities;
    for (unsigned i=0;i<entities.size();++i)
        if (can_talk(i,pose)) speaker=i;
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
    // ActorGrid::move already vetoes a foreign destination cell before
    // querying this second, radius-based contact.
    const vortex::GridOccupancy grid{128,128,1<<16,occupants_};
    return grid.firstWithin(x,y,radius,[&](int index)->std::optional<vortex::GridPosition> {
        const auto& entity=instances().entities[index];
        if (projectile && (owner==unsigned(index) || entity.dispatch()==4)) return {};
        return vortex::GridPosition{entity.x(),entity.y()};
    },vacatedCell);
}

}
