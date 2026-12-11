#pragma once
#include "world/camera_pose.h"
#include <vortex/core/geometry/incremental_line.h>
#include <array>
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
    unsigned entity;
    int column;
    std::int64_t depth;
    bool friendly;
};

struct WeaponSight {
    std::optional<unsigned> selection;
    unsigned labelSlot{};
    std::optional<SightCandidate> candidate; // EDI in A4C2h, used for the acquisition box.
    int column=128;
    std::array<std::optional<SightCandidate>,4> locks{};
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

struct Projectile {
    std::uint32_t x,y;
    unsigned life,type,impactBase,impactCount;
    std::optional<unsigned> target;
    vortex::IncrementalLine line;
    bool impact{}, firstFrame=true;
    unsigned impactAge{};
    std::optional<unsigned> owner;
    bool guidesToPlayer{};
    std::int8_t power{};
    unsigned impact_frame() const { return impactBase+impactAge/14; }
};

// Original 256 level-local records, oldest first. Targets index the active level.
class Projectiles {
public:
    static constexpr unsigned launcherOwner=0xfffffffeu; // DOS owner field for a floor launcher.
    void burst(CameraPose,const CameraProjection&,const ProjectileDefinition&);
    const auto& records() const { return records_; }
    bool fire(WeaponState&,PlayerState&,GameRandom&,const CameraProjection&,CameraPose,const WeaponSight&);
    bool fire_actor(unsigned owner,const EntitySpriteInstance&,const ProjectileDefinition&,CameraPose player);
    void advance(Level&,unsigned ticks,CameraPose player,const PlayerHitHandler& hitPlayer = {});
    void presented() { for (auto& p:records_) p.firstFrame=false; }
private:
    static constexpr unsigned capacity=256;
    bool launch(std::uint32_t x,std::uint32_t y,const ProjectileDefinition&,vortex::IncrementalLine,
                std::optional<unsigned> owner,std::optional<unsigned> target);
    std::vector<Projectile> records_;
};
}
