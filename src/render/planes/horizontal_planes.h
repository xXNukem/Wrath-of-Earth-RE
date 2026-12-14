#pragma once

#include "geometry/camera.h"
#include "resources/plane_tables.h"
#include "render/visited_cells.h"
#include "render/grid_resources.h"
#include <vortex/render/first_person/indexed_grid.h>

namespace woe {
class Panorama;

vortex::first_person::IndexedGridView grid_view(const GridResources&,const PlaneTables&,const Panorama&,
    CameraPose,const Viewport&, Shading shading = Shading::original_static);
// One hit per physical column and a full viewport of pixels. An empty
// ceiling_zero disables coverage output. Otherwise supply the upper half.
void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame);
}
