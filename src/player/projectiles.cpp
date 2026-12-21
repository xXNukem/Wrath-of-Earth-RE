#include "world/projectiles.h"
#include "player/collision.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "geometry/camera.h"
#include "world/level.h"
#include <vortex/core/geometry/box_contact.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
namespace {
vortex::effects::LockMode lock_mode(unsigned weapon, unsigned selector) {
    using vortex::effects::LockMode;
    if (weapon == 6) return LockMode::multiple;
    if (!selector) return LockMode::fixed;
    return selector == 2 ? LockMode::snap : LockMode::track;
}
}

void WeaponSight::update(unsigned weapon,unsigned selector,const std::vector<SightCandidate>& candidates,bool step) {
    // A41Ah selects acquisition mode. A4C2h retains a prospective target
    // independently of the confirmed lock. F2 excludes allies only in salvos.
    const auto mode = lock_mode(weapon, selector);
    acquire({256,128,16,8,4},mode,selection==weapon,step,candidates,[](const auto& c) {
        const bool eligible = c.depth > SightCandidate::depth_threshold;
        return vortex::effects::TargetColumn{c.column,true,eligible,eligible && !c.friendly};
    });
    selection=weapon;
}

bool Projectiles::fire(WeaponState& weapons,PlayerState& player,GameRandom& random,
                       const CameraProjection& camera,CameraPose pose,const WeaponSight& sight) {
    const auto& weapon=weapons.catalog[weapons.selected()];
    const bool guided=weapon.guidance==WeaponGuidance::homing;
    const bool current=sight.selection==weapons.selected();
    const unsigned locks=current ? sight.count() : 0;
    const auto count=weapons.consume_for_attack(true,locks,available(),player,random);
    if (!count) return false;
    const bool radar=current && player.condition(SuitSystem::radar)>0x4000;
    const auto direction=camera.shot_direction(pose.heading,radar ? sight.column : 128);
    const auto accepted = launchBatch(count, [&](unsigned index) {
        std::optional<unsigned> target;
        if (guided) target=sight.locked(index).entity;
        return describe(pose.x,pose.y,weapon,vortex::IncrementalLine(direction.dx,direction.dy),{},target);
    });
    if (accepted) muzzle(records().back(), direction.dx, direction.dy);
    return accepted != 0;
}

void Projectiles::burst(CameraPose source,const CameraProjection& camera,const ProjectileDefinition& definition) {
    // 1930h allocates newest-first in descending angular order.
    const auto accepted = launchBatch(32, [&](unsigned index) {
        const auto ray=camera.direction(0xf80-0x80*index);
        return describe(source.x,source.y,definition,vortex::IncrementalLine(ray.dx,ray.dy),launcherOwner,{});
    });
    if (accepted) muzzle(records().back(), 0, 0, true);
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

// DD48h tests terrain first, then eligible actors, then the player.
struct FlightRules {
    struct Victim { AttackHitKind kind; std::optional<unsigned> actor; };
    Level& level;
    CameraPose player;
    const PlayerHitHandler& hitPlayer;

    void guide(Projectile& shot) const {
        if (shot.guidesToPlayer) correct_course(shot,player.x,player.y);
        else if (shot.target) {
            const auto& target=level.actor(*shot.target);
            if (target.state()<4) correct_course(shot,target.x(),target.y());
        }
    }
    std::optional<Victim> target(const Projectile& shot,vortex::effects::FlightPoint p) const {
        if (const auto actor=level.projectile_occupant(p.x,p.y,shot.owner))
            return Victim{AttackHitKind::actor,actor};
        const vortex::BoxBounds suit{{double(player.x)-0x6800,double(player.y)-0x6800},
                                     {double(player.x)+0x6800,double(player.y)+0x6800}};
        if (shot.owner && suit.contains({double(p.x),double(p.y)})) return Victim{AttackHitKind::player,{}};
        return {};
    }
    bool impact(const Projectile& shot,vortex::effects::FlightPoint p,
                const std::optional<vortex::effects::Impact>&,const std::optional<Victim>& victim) const {
        const auto contact=victim.value_or(Victim{AttackHitKind::terrain,{}});
        const AttackHit hit{contact.kind,shot.owner,contact.actor,shot.type,std::uint32_t(p.x),std::uint32_t(p.y)};
        const bool killedActor=level.projectile_hit(hit,shot,player,hitPlayer);
        level.projectiles.impact_flash(shot, killedActor);
        return !killedActor && hit.kind!=AttackHitKind::player;
    }
};
}

void Projectiles::advance(Level& level,unsigned ticks,CameraPose player,const PlayerHitHandler& hitPlayer) {
    Flights::advance(std::min(ticks,128u)/2,0x1800,projectile_terrain(level),FlightRules{level,player,hitPlayer});
}
}
