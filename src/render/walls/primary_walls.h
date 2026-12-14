#pragma once

#include "geometry/viewport.h"
#include <vortex/render/first_person/walls/tabulated_walls.h>

#include <optional>

namespace woe {
class Level;

int face_offset(unsigned face);
int primary_wall_slot(const Level& level, int kind, unsigned appearance, unsigned face);
std::optional<vortex::first_person::GridCellShape> cell_shape(int kind);
vortex::first_person::GridWallProfile wall_profile(const Viewport& view);
vortex::first_person::GridWallPolicy wall_policy(const Level&,vortex::IndexedLighting tables={});
}
