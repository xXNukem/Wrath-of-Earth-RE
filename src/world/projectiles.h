#pragma once
#include "world/camera_pose.h"
#include <vortex/core/geometry/incremental_line.h>
#include <array>
#include <optional>
#include <vector>

namespace woe {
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

struct Projectile {
    std::uint32_t x,y;
    unsigned life,type,impactBase,impactCount;
    std::optional<unsigned> target;
    vortex::IncrementalLine line;
    bool impact{}, firstFrame=true;
    unsigned impactAge{};
    unsigned impact_frame() const { return impactBase+impactAge/14; }
};

// Original 256 level-local records, oldest first. Targets index the active level.
class Projectiles {
public:
    const auto& records() const { return records_; }
    void fire(WeaponState&,PlayerState&,GameRandom&,const CameraProjection&,CameraPose,const WeaponSight&);
    void advance(Level&,unsigned ticks);
    void presented() { for (auto& p:records_) p.firstFrame=false; }
private:
    std::vector<Projectile> records_;
};
}
