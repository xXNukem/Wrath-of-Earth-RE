#pragma once

#include "game/camera.h"
#include <vortex/render/first_person/raycast/grid_traversal.h>

namespace woe {
// Fixed-point depth and along-face coordinate for successive crossings of one axis.
struct CrossingAxis {
    int cell, sign, first_depth, depth_step, first_coordinate, coordinate_step;
    int depth(int entered_cell) const;
    std::uint16_t coordinate(int entered_cell) const;
};

struct GridProjection {
    CrossingAxis x,y;
    vortex::GridRay traversal_ray() const;
};

std::array<GridProjection,scene_width> grid_projections(
    RscArchive& archive, CameraPose pose, const std::array<ColumnRay,scene_width>& rays);
}
