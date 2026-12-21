#pragma once
#include "render/walls/primary_walls.h"
#include "world/level.h"

#include <vortex/core/geometry/cell.h>
#include <vortex/render/first_person/raycast/grid_traversal.h>

namespace woe {
// Order of Vortex CellSide and LevelSource::grid material arrays.
inline constexpr unsigned grid_faces[]{vortex::gridMinY, vortex::gridMinX, vortex::gridMaxY,
                                       vortex::gridMaxX};
inline vortex::CellShape footprint(int kind) {
    const auto shape = cell_shape(kind);
    if (!shape) return vortex::CellShape::empty;
    return *shape == vortex::first_person::GridCellShape::full ? vortex::CellShape::full
                                                               : vortex::CellShape::inset;
}
inline bool exposed_band(const Level& level, int x, int y, unsigned side) {
    constexpr int dx[]{0, -1, 0, 1}, dy[]{-1, 0, 1, 0};
    x += dx[side];
    y += dy[side];
    return x >= 0 && y >= 0 && x < 128 && y < 128 && !level.attribute(x, y, 2);
}
}
