#pragma once
#include "resources/projectile_catalog.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace woe {
enum class WeaponSupply { plasma, rockets, homing, battery, unlimited };
enum class WeaponGuidance { none, trackingSight, homing };

struct WeaponDefinition : ProjectileDefinition {
    std::string name, ammunitionLabel;
    std::vector<std::uint8_t> nameGlyphs;
    std::array<std::vector<std::uint8_t>,5> fieldGlyphs;
    WeaponSupply supply;
    WeaponGuidance guidance;
    unsigned range, relativePower;
    std::uint16_t cost, reloadTicks;
    std::uint8_t sightSelector;
    unsigned displayed_reload() const { return reloadTicks / 4; }
};

using WeaponCatalog = std::array<WeaponDefinition,7>;
WeaponCatalog load_weapon_catalog(const std::filesystem::path& executable);
}
