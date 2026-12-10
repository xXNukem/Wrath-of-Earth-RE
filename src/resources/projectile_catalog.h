#pragma once
#include <array>
#include <cstdint>
#include <istream>

namespace woe {
struct ProjectileDefinition {
    std::uint8_t projectileType;
    std::uint16_t lifetime;
    unsigned impactBase,impactCount;
    bool correctsCourse;
};
using ProjectileCatalog=std::array<ProjectileDefinition,21>;
ProjectileCatalog read_projectile_catalog(std::istream& executable);
}
