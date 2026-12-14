#include "render/planes/horizontal_planes.h"
#include "geometry/viewport.h"
#include "resources/panorama.h"
#include "world/level.h"

#include <cstddef>
#include <stdexcept>

namespace woe {
using vortex::first_person::IndexedGridView;
using vortex::first_person::RenderWorkers;

IndexedGridView grid_view(const GridResources& resources,const PlaneTables& tables,const Panorama& sky,
                          CameraPose pose,const Viewport& view, Shading shading) {
    constexpr int rows=scene_height/2;
    const bool infrared = shading == Shading::infrared;
    const int origin = infrared ? Panorama::infrared_column : (4095-int(pose.heading & 4095))/8;
    vortex::first_person::GridPlaneView planes{
        128,128,view.columns,view.rows/2,view.scale,int(pose.x),int(pose.y),0,0,
        view.focal,64,origin,infrared ? view.columns : 2,true,tables.distances.data()};
    if (view.tables) {
        planes.distances=view.tables->distances.data();
        planes.panoramaRows=&view.tables->skyRows;
        if (!infrared) {
            planes.panoramaGroup=1;
            planes.panoramaColumns=&view.tables->skyColumns;
            planes.panoramaPeriod=512;
        }
    }
    return {planes,tables.colors,{sky.pixels().data(),Panorama::stride,rows,tables.colors.data()},
        &resources,[](const void* ctx,int x,int y) {
            const auto& level=static_cast<const GridResources*>(ctx)->level;
            return vortex::first_person::GridTiles{level.attribute(x,y,1),level.attribute(x,y,2)};
        },GridResources::image,{},255};
}

void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, RenderWorkers& workers, WallFrame& frame) {
    const auto width = frame.hits.size();
    if (width % scene_width || width > scene_width * Viewport::max_scale)
        throw std::invalid_argument("Invalid plane width");
    const Viewport viewport(static_cast<int>(width / scene_width));
    const auto count = width * std::size_t(viewport.height());
    if (frame.pixels.size() < count ||
        (!frame.ceiling_zero.empty() && frame.ceiling_zero.size() < count / 2))
        throw std::invalid_argument("Incomplete plane target");

    const auto tables=load_plane_tables(archive,palette);
    const GridResources resources{level,textures};
    auto view=grid_view(resources,tables,sky,pose,viewport);
    view.planes.forwardX=forward.dx;
    view.planes.forwardY=forward.dy;
    view.hits=&frame.hits;
    view.visible=visited.data();
    view.visibleCount=visited.size();
    auto* mask = frame.ceiling_zero.empty() ? nullptr : frame.ceiling_zero.data();
    const vortex::first_person::GridPlaneTarget target{frame.pixels.data(), mask, view.panorama};
    vortex::first_person::IndexedGridFrame{}.planes(workers,view,&target);
}
}
