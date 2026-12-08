#pragma once

#include <array>
#include <cstdint>
#include "geometry/viewport.h"

namespace woe {
class RscArchive;
struct CameraTables {
    std::array<std::int32_t,1024> quarterTurn;
    std::array<int,scene_width> offsets;
};
CameraTables loadCameraTables(RscArchive&);
using GridSlopes = std::array<int,1024>;
GridSlopes load_grid_slopes(RscArchive& archive);
}
