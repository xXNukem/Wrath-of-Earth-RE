#pragma once

#include <cstdint>
#include <vector>

namespace woe {
enum class Shading { original_static, unshaded };

struct WallHit {
    int x, y, kind, slot, column, depth, scale;
    unsigned face;
    std::uint8_t shade_attribute;
};

struct WallFrame {
    std::vector<std::uint32_t> pixels;
    std::vector<WallHit> hits;
    std::vector<std::uint8_t> ceiling_zero; // Visible upper-half samples for IM-009.
};

}
