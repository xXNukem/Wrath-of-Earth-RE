#pragma once

#include <optional>
#include <vortex/render/first_person/raycast/tabulated_projection.h>

namespace woe {
class Level;

int primary_wall_slot(const Level& level, int kind, unsigned appearance, unsigned face);

std::optional<vortex::first_person::GridCellShape> cell_shape(int kind);
}
