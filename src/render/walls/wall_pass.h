#pragma once

#include "resources/projection_tables.h"
#include "geometry/camera.h"
#include "resources/plane_tables.h"
#include "render/visited_cells.h"
#include "render/walls/secondary_faces.h"

namespace woe {
struct WallTraceScratch {
    std::vector<ColumnRay> columns;
    std::vector<vortex::first_person::GridProjection> projections;
    std::vector<vortex::GridRay> rays;
    std::vector<int> boundaries;
};
ColumnRay trace_walls(const Level& level, const CameraProjection& camera, const GridSlopes& slopes,
                      CameraPose pose, Viewport view, vortex::first_person::RenderWorkers& workers,
                      VisitedCells& visited, std::vector<SecondaryColumn>& secondary, WallFrame& frame, WallTraceScratch& scratch);
std::array<vortex::first_person::VerticalSpan,2> primary_spans(const WallHit&,Viewport);
}
