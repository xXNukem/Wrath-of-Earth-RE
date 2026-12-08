#pragma once

#include "geometry/viewport.h"
#include <array>
#include <cstdint>

namespace woe {
class RscArchive;
struct NormalPalette;
struct PlaneTables {
    std::array<int,scene_height / 2> distances;
    std::array<std::uint32_t,256> colors;
};
PlaneTables load_plane_tables(RscArchive& archive, const NormalPalette& palette);
}
