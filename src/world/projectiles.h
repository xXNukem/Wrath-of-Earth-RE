#pragma once
#include "world/camera_pose.h"
#include <vortex/core/graphics/light.h>
#include <vortex/effects/directed_projectiles.h>
#include <cstdint>
#include <optional>
#include <functional>
#include <vector>

namespace woe {
struct ProjectileDefinition;
struct EntitySpriteInstance;
class Level;
class CameraProjection;
class WeaponState;
class PlayerState;
class GameRandom;

struct SightCandidate {
    // Both the HUD contact and target acquisition require a strictly greater depth.
    static constexpr std::int64_t depth_threshold = 0x11f9a;

    unsigned entity;
    int column;
    std::int64_t depth;
    bool friendly;
};

struct WeaponSight : vortex::effects::TargetLocks<SightCandidate,4> {
    WeaponSight() : TargetLocks(128) {}
    std::optional<unsigned> selection;
    void update(unsigned weapon,unsigned selector,const std::vector<SightCandidate>& candidates,bool step);
};

using PlayerHitHandler = std::function<void(std::int8_t)>;

enum class AttackHitKind { terrain, actor, player, contact };
struct AttackHit {
    AttackHitKind kind;
    std::optional<unsigned> owner, victim; // Actor ordinals, FFFFFFFEh for a floor launcher, or an empty owner for the player.
    unsigned attack; // Projectile type without the birth bit, or FS:5440h argument for contact.
    std::uint32_t x,y;
};

struct Projectile : vortex::effects::DirectedProjectile {
    unsigned type{};
    std::optional<unsigned> target;
    std::optional<unsigned> owner;
    bool guidesToPlayer{};
    std::int8_t power{};
    std::uint16_t impactSound{};
    std::uint64_t generation{};
    unsigned impact_frame() const { return impactFrame(); }
};

// Original 256 level-local records, oldest first. Targets index the active level.
class Projectiles : private vortex::effects::DirectedProjectiles<256,Projectile> {
    using Flights=vortex::effects::DirectedProjectiles<256,Projectile>;
public:
    using Flights::records;
    using Flights::revision;
    using Flights::presented;
    using Flights::publish;
    static constexpr unsigned launcherOwner=0xfffffffeu; // DOS owner field for a floor launcher.
    // 77DCh. The original scripts supply cell centres and cardinal headings.
    bool fire_scripted(CameraPose,const ProjectileDefinition&);
    void burst(CameraPose,const CameraProjection&,const ProjectileDefinition&);
    bool fire(WeaponState&,PlayerState&,GameRandom&,const CameraProjection&,CameraPose,const WeaponSight&);
    bool fire_actor(unsigned owner,const EntitySpriteInstance&,const ProjectileDefinition&,CameraPose player);
    void advance(Level&,unsigned ticks,CameraPose player,const PlayerHitHandler& hitPlayer = {});
    void capture_flashes(bool enabled) { capture_ = enabled; }
    bool capturing() const { return capture_; }
    void advance_clock(unsigned ticks) {
        ticks_ += ticks;
        if (!pulses_.lights().empty()) pulses_.retire(seconds());
    }
    double seconds() const { return ticks_ * (4659. / 1193182); }
    const auto& flashes() const { return pulses_.lights(); }
    void mine_flash(std::uint32_t x, std::uint32_t y);
    void impact_flash(const Projectile&, bool destruction);

private:
    bool capture_{};
    std::uint64_t ticks_{}, serial_{};
    vortex::lighting::Pulses pulses_;
    void muzzle(const Projectile&, double dx, double dy, bool burst = false);
    Launch describe(std::uint32_t x, std::uint32_t y, const ProjectileDefinition&, vortex::IncrementalLine,
                    std::optional<unsigned> owner, std::optional<unsigned> target);
};
}
