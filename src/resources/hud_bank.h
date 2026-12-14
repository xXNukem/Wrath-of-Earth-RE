#pragma once

#include "resources/sprites.h"
#include <vortex/core/graphics/indexed_runs.h>

#include <array>
#include <vector>

namespace woe {
class RscArchive;

// The decoder owns the unpacked image, including the leading VGA columns.
struct HudPiece : vortex::IndexedRunImage {
    unsigned bits_per_index{};
};

struct HudBank {
    static constexpr unsigned original_sprite_count = 202; // 808 decoded directory bytes in 999.
    static constexpr unsigned piece_count = 97;
    std::vector<Sprite> sprites; // First two streams of 999, in original slot order.
    std::array<HudPiece, piece_count> pieces; // Third stream.

    static HudBank load(RscArchive& archive);
};
}
