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
struct PrimarySurface {
    const IndexedTexture& texture;
    std::optional<unsigned> shade;
};
PrimarySurface resolve_primary(const WallHit&,Viewport,const TextureSlots&,const ShadeTables*);
void append_primary_spans(const WallHit& hit, Viewport view, const IndexedTexture& texture,
                          bool shaded, unsigned offset, std::vector<vortex::first_person::VerticalSpan>& spans);
void draw_primary_walls(const TextureSlots& textures, const PlaneTables& planes, Viewport view,
                        const ShadeTables* shades, vortex::first_person::RenderWorkers& workers, WallFrame& frame,
                        vortex::first_person::SpanBatch& batch,std::vector<std::uint32_t>& samples);
}
