#include "world/projectiles.h"
#include "player/collision.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "geometry/camera.h"
#include "world/level.h"
#include <algorithm>
#include <cmath>

namespace woe {
void WeaponSight::update(unsigned weapon,unsigned selector,const std::vector<SightCandidate>& candidates,bool step) {
    const bool previouslyLocked=selection==weapon && locks[0].has_value();
    selection=weapon;
    locks={};
    labelSlot=0;
    std::optional<SightCandidate> aligned,nearest;
    unsigned slot=0;
    for (const auto& c:candidates) {
        if (unsigned(c.column)>=256) continue;
        if (((c.column+8)&255)/16==column/16) aligned=c;
        if (c.depth<=0x11f9a) continue;
        nearest=c;
        if (weapon==6 && !c.friendly) {
            labelSlot=slot;
            locks[slot]=c;
            slot=(slot+1)%locks.size();
        }
    }
    candidate=weapon==6 ? std::nullopt : nearest;
    if (weapon==6) { column=128; return; }
    // A41Ah dispatches fixed, tracking-plasma and short-range missile sights.
    if (!selector) { column=128; locks[0]=aligned; return; }
    const int goal=nearest ? nearest->column : 128;
    if (selector==2 || (nearest && (aligned || previouslyLocked)) || std::abs(goal-column)<=4) {
        column=goal;
        locks[0]=nearest;
    } else if (step) column+=goal>column ? 4 : -4;
}

bool Projectiles::fire(WeaponState& weapons,PlayerState& player,GameRandom& random,
                       const CameraProjection& camera,CameraPose pose,const WeaponSight& sight) {
    const auto& weapon=weapons.catalog[weapons.selected()];
    const bool guided=weapon.guidance==WeaponGuidance::homing;
    const bool current=sight.selection==weapons.selected();
    const auto locked=[](const auto& candidate){ return candidate.has_value(); };
    const unsigned locks=current ? std::count_if(sight.locks.begin(),sight.locks.end(),locked) : 0;
    const auto count=weapons.consume_for_attack(true,locks,capacity-records_.size(),player,random);
    if (!count) return false;
    const bool radar=current && player.condition(SuitSystem::radar)>0x4000;
    const auto direction=camera.shot_direction(pose.heading,radar ? sight.column : 128);
    auto next=sight.locks.begin();
    for (unsigned i=0;i<count;++i) {
        std::optional<unsigned> target;
        if (guided) {
            next=std::find_if(next,sight.locks.end(),locked);
            target=(*next)->entity;
            ++next;
        }
        launch(pose.x,pose.y,weapon,vortex::IncrementalLine(direction.dx,direction.dy),{},target);
    }
    return true;
}

void Projectiles::burst(CameraPose source,const CameraProjection& camera,const ProjectileDefinition& definition) {
    // 1930h allocates newest-first in descending angular order.
    for (int heading=0xf80;heading>=0;heading-=0x80) {
        const auto ray=camera.direction(heading);
        if (!launch(source.x,source.y,definition,vortex::IncrementalLine(ray.dx,ray.dy),launcherOwner,{})) break;
    }
}

namespace {
void correct_course(Projectile& shot,std::uint32_t x,std::uint32_t y) {
    const auto dx=std::int64_t(x)-shot.x;
    const auto dy=std::int64_t(y)-shot.y;
    // F044h/F086h tests the zero component for the sign of a cardinal course.
    if (!dy) shot.line=vortex::IncrementalLine(1,0);
    else if (!dx) shot.line=vortex::IncrementalLine(0,1);
    else shot.line=vortex::IncrementalLine(dx,dy);
}

void advance_projectile(Projectile& shot,Level& level,const vortex::effects::CollisionQuery& terrain,
                        CameraPose player,const PlayerHitHandler& hitPlayer) {
    if (!shot.life || !--shot.life) return;
    if (shot.impact) {
        if (++shot.impactAge==14*shot.impactCount) shot.life=0;
        return;
    }
    shot.line.advance([&](bool alongY,int sign) {
        const int displacement=sign*0x1800;
        const auto x=std::int64_t(shot.x)+(alongY ? 0 : displacement);
        const auto y=std::int64_t(shot.y)+(alongY ? displacement : 0);
        const vortex::effects::Vec3 from{double(shot.x),double(shot.y)}, to{double(x),double(y)};
        // DD48h tests terrain, eligible actor, then the player before committing this axis.
        AttackHit hit{AttackHitKind::terrain,shot.owner,{},shot.type,std::uint32_t(x),std::uint32_t(y)};
        if (!terrain.trace(terrain.context,from,to)) {
            hit.victim=level.projectile_occupant(x,y,shot.owner);
            if (hit.victim) hit.kind=AttackHitKind::actor;
            else if (shot.owner && std::abs(std::int64_t(player.x)-x)<=0x6800 &&
                     std::abs(std::int64_t(player.y)-y)<=0x6800) hit.kind=AttackHitKind::player;
            else {
                shot.x=hit.x;
                shot.y=hit.y;
                return true;
            }
        }
        const bool killedActor=level.projectile_hit(hit,shot,player,hitPlayer);
        if (killedActor || hit.kind==AttackHitKind::player) shot.life=0; // E13Fh unlinks before the next substep.
        else {
            shot.impact=true;
            shot.firstFrame=false;
        }
        return false;
    });
}
}

void Projectiles::advance(Level& level,unsigned ticks,CameraPose player,const PlayerHitHandler& hitPlayer) {
    // EFCCh sets a new error once per update. DD48h preserves it between substeps.
    for (auto& shot:records_) {
        if (shot.impact) continue;
        if (shot.guidesToPlayer) correct_course(shot,player.x,player.y);
        else if (shot.target) {
            const auto& target=level.actor(*shot.target);
            if (target.state()<4) correct_course(shot,target.x(),target.y());
        }
    }
    const auto terrain=projectile_terrain(level);
    const auto steps=std::min(ticks,128u)/2;
    for (unsigned step=0;step<steps;++step)
        for (auto it=records_.rbegin();it!=records_.rend();++it) advance_projectile(*it,level,terrain,player,hitPlayer);
    const auto expired=[](const Projectile& shot){ return !shot.life; };
    records_.erase(std::remove_if(records_.begin(),records_.end(),expired),records_.end());
}
}
