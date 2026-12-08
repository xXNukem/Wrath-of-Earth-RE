#pragma once

#include "geometry/camera.h"
#include "resources/plane_tables.h"
#include "resources/texture_library.h"
#include "render/visited_cells.h"
#include <vortex/render/first_person/planes/grid_planes.h>
#include <vector>

namespace vortex::first_person { class RenderWorkers; }
namespace woe {
class Panorama;
class ShadeTables;
struct WallFrame;
using PlaneInterval = vortex::first_person::GridPlaneInterval;
using PlaneVisitor = vortex::first_person::GridPlaneVisitor;
void render_horizontal_planes(const PlaneTables& tables, const Level& level,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame, PlaneVisitor visitor = nullptr, void* context = nullptr,
                              const ShadeTables* shades = nullptr,
                              vortex::first_person::GridPlaneScratch* scratch = nullptr);
void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame);
}
