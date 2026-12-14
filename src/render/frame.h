#pragma once

#include <vortex/render/first_person/walls/tabulated_walls.h>
#include <cstdint>
#include <vector>

namespace woe {
enum class Shading { original_static, unshaded, infrared };

using WallHit = vortex::first_person::GridWallHit;

struct WallFrame {
    std::vector<std::uint32_t> pixels;
    std::vector<WallHit> hits;
    std::vector<std::uint8_t> ceiling_zero; // Visible upper-half samples for IM-009.
};

}
