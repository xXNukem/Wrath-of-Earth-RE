#pragma once

#include "resources/sprites.h"
#include <cstddef>

namespace woe {
class RscArchive;

// Each run covers every pixel from (x,y) downwards for length rows.
// Uncovered locations are transparent. Covered index zero is opaque.
struct HudRun {
    unsigned x, y, length;
    std::size_t first_index;
};

struct HudPiece {
    unsigned width{}, height{}; // Includes leading space and all encoded VGA columns.
    unsigned bits_per_index{};
    std::vector<HudRun> runs;
    std::vector<std::uint8_t> indices; // In DOS run order, unpacked.
};

struct HudBank {
    static constexpr unsigned original_sprite_count = 202; // 808 decoded directory bytes in 999.
    static constexpr unsigned piece_count = 97;
    std::vector<Sprite> sprites; // First two streams of 999, in original slot order.
    std::array<HudPiece, piece_count> pieces; // Third stream.

    static HudBank load(RscArchive& archive);
};
}
