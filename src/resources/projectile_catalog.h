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
    std::uint16_t impactSound{};
    std::int8_t power; // Signed FS:1EF9h entry.
};
using ProjectileCatalog=std::array<ProjectileDefinition,21>;
ProjectileCatalog read_projectile_catalog(std::istream& executable);
}
