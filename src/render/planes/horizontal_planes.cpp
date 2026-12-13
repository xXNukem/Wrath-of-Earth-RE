#include "render/planes/horizontal_planes.h"
#include "world/level.h"
#include "resources/panorama.h"

namespace woe {
using namespace vortex::first_person;

IndexedGridView grid_view(const GridResources& resources,const PlaneTables& tables,const Panorama& sky,
                          CameraPose pose,Viewport view) {
    constexpr int rows=scene_height/2;
    const GridPlaneView planes{128,128,scene_width,rows,view.scale,int(pose.x),int(pose.y),0,0,
        176,64,(4095-int(pose.heading & 4095))/8,2,true,tables.distances.data()};
    return {planes,tables.colors,{sky.pixels().data(),Panorama::stride,rows,tables.colors.data()},
        &resources,[](const void* ctx,int x,int y) {
            const auto& level=static_cast<const GridResources*>(ctx)->level;
            return GridTiles{level.attribute(x,y,1),level.attribute(x,y,2)};
        },GridResources::image,{},255};
}

void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, RenderWorkers& workers, WallFrame& frame) {
    const auto tables=load_plane_tables(archive,palette);
    const GridResources resources{level,textures};
    auto view=grid_view(resources,tables,sky,pose,Viewport(int(frame.hits.size())/scene_width));
    view.planes.forwardX=forward.dx;
    view.planes.forwardY=forward.dy;
    view.hits=&frame.hits;
    view.visible=visited.data();
    view.visibleCount=visited.size();
    const GridPlaneTarget target{frame.pixels.data(),frame.ceiling_zero.data(),view.panorama};
    IndexedGridFrame{}.planes(workers,view,&target);
}
}
