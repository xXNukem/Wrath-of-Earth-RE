#pragma once

#include "resources/sprites.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace woe {
class RscArchive;
struct HudBank;

struct ItemDescriptor {
    std::uint16_t nameOffset;
    std::vector<std::uint8_t> name; // Original HUD glyph indices, without the FF terminator.
    std::uint8_t effect, magnitude;
    bool admitted, automatic;
    std::uint16_t spriteBase;
    std::uint8_t initialPhase, frameCount;
    std::optional<unsigned> iconPiece;

    const Sprite& sprite(const HudBank& bank, unsigned phase) const;
};

struct ItemCatalog {
    static constexpr unsigned count = 77;
    // FS:52B9h ends at FS:5329h (the systems panel selection).
    static constexpr unsigned iconCount = 56;
    std::array<ItemDescriptor, count> items;
    std::array<std::uint8_t,10> pickupPrefix;
    std::vector<std::uint8_t> ecmReady, ecmLow, ecmDrained, ecmDestroyed, mineArmed, launcherArmed;

    std::vector<std::uint8_t> pickup_text(unsigned id) const;
    static ItemCatalog load(RscArchive& archive, const std::filesystem::path& exe);
    static ItemCatalog decode(const std::vector<std::uint8_t>& setup,
                              const std::array<std::uint8_t, 2 * iconCount>& icons);
};
}
