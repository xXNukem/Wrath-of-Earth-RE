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

void Projectiles::fire(WeaponState& weapons,PlayerState& player,GameRandom& random,
                       const CameraProjection& camera,CameraPose pose,const WeaponSight& sight) {
    const auto& weapon=weapons.catalog[weapons.selected()];
    const bool guided=weapon.guidance==WeaponGuidance::homing;
    const bool current=sight.selection==weapons.selected();
    const auto locked=[](const auto& candidate){ return candidate.has_value(); };
    const unsigned locks=current ? std::count_if(sight.locks.begin(),sight.locks.end(),locked) : 0;
    constexpr unsigned capacity=256;
    records_.reserve(capacity);
    const auto count=weapons.consume_for_attack(true,locks,capacity-records_.size(),player,random);
    if (!count) return;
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
        records_.push_back({pose.x,pose.y,weapon.lifetime,unsigned(weapon.projectileType&127),
                            weapon.impactBase,weapon.impactCount,target,
                            vortex::IncrementalLine(direction.dx,direction.dy)});
    }
}

namespace {
void correct_course(Projectile& shot,const EntitySpriteInstance& target) {
    if ((target.dispatch()&7)>=4) return;
    const auto dx=std::int64_t(target.x())-shot.x;
    const auto dy=std::int64_t(target.y())-shot.y;
    // F044h/F086h tests the zero component for the sign of a cardinal course.
    if (!dy) shot.line=vortex::IncrementalLine(1,0);
    else if (!dx) shot.line=vortex::IncrementalLine(0,1);
    else shot.line=vortex::IncrementalLine(dx,dy);
}

void advance_projectile(Projectile& shot,const vortex::effects::CollisionQuery& contacts) {
    if (!shot.life || !--shot.life) return;
    if (shot.impact) {
        if (++shot.impactAge==14*shot.impactCount) shot.life=0;
        return;
    }
    const bool clear=shot.line.advance([&](bool alongY,int sign) {
        const vortex::effects::Vec3 from{double(shot.x),double(shot.y)};
        auto to=from;
        const int displacement=sign*0x1800;
        (alongY ? to.y : to.x)+=displacement;
        if (contacts.trace(contacts.context,from,to)) return false;
        (alongY ? shot.y : shot.x)+=displacement;
        return true;
    });
    if (!clear) {
        shot.impact=true;
        shot.firstFrame=false;
    }
}
}

void Projectiles::advance(Level& level,unsigned ticks) {
    // EFCCh sets a new error once per update. DD48h preserves it between substeps.
    for (auto& shot:records_) {
        if (shot.target && !shot.impact)
            correct_course(shot,level.instances().entities.at(*shot.target));
    }
    const auto contacts=projectile_contacts(level);
    const auto steps=std::min(ticks,128u)/2;
    for (unsigned step=0;step<steps;++step)
        for (auto it=records_.rbegin();it!=records_.rend();++it) advance_projectile(*it,contacts);
    const auto expired=[](const Projectile& shot){ return !shot.life; };
    records_.erase(std::remove_if(records_.begin(),records_.end(),expired),records_.end());
}
}
