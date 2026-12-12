#include <vortex/core/graphics/indexed_material.h>
#include "render/planes/horizontal_planes.h"
#include "render/frame.h"
#include "world/level.h"
#include "resources/shade_tables.h"
#include "resources/panorama.h"
#include <vortex/render/first_person/render_workers.h>

namespace woe {
namespace {
constexpr int rows = scene_height / 2;
struct PlanePolicy {
    const Level& level;
    const TextureSlots& textures;
    const VisitedCells& visited;
    const WallFrame& frame;
    const ShadeTables* shades;
    const PlaneTables& tables;
    int scale;
};

vortex::first_person::GridPlaneMaterials cell_materials(void* context, int x, int y, int nativeRow) {
    const auto& policy=*static_cast<const PlanePolicy*>(context);
    const auto& colors=policy.tables.colors;
    if (!policy.visited[y*128+x].load(std::memory_order_relaxed))
        return {-1,-1,{}, {},{},colors[255]};
    const auto floor=policy.level.attribute(x,y,1);
    const auto ceiling=policy.level.attribute(x,y,2);
    const auto shade=policy.shades ? policy.shades->plane_table(policy.level.scene_light(x,y),nativeRow) : std::nullopt;
    const auto* lut=shade ? policy.shades->translation(*shade) : nullptr;
    auto material=[&](unsigned slot,int key) {
        return vortex::IndexedMaterial{require_texture(policy.textures,slot).indices.data(),64,64,colors.data(),lut,key};
    };
    return {floor,ceiling,shade,material(floor,-1),material(ceiling,0),colors[255]};
}
bool visible(void* context,int x,int row) {
    const auto& policy=*static_cast<const PlanePolicy*>(context);
    const auto& hit=policy.frame.hits[x];
    return !hit.kind || row>=hit.scale+policy.scale;
}
}

void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame) {
    render_horizontal_planes(load_plane_tables(archive,palette),level,textures,sky,pose,forward,visited,workers,frame);
}

void render_horizontal_planes(const PlaneTables& tables, const Level& level,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame, PlaneVisitor visitor, void* context, const ShadeTables* shades,
                              vortex::first_person::GridPlaneScratch* scratch) {
    const Viewport view(int(frame.hits.size())/scene_width);
    if (shades) level.prepare_lighting();
    PlanePolicy policy{level,textures,visited,frame,shades,tables,view.scale};
    const vortex::first_person::GridPlaneView grid{128,128,scene_width,rows,view.scale,
        int(pose.x),int(pose.y),forward.dx,forward.dy,176,64,
        (4095-int(pose.heading & 4095))/8,2,true,tables.distances.data()};
    const vortex::first_person::GridPlaneTarget target{frame.pixels.data(),frame.ceiling_zero.data(),
        {sky.pixels().data(),Panorama::stride,rows,tables.colors.data()}};
    vortex::first_person::GridPlaneScratch local;
    vortex::first_person::renderGridPlanes(grid,{&policy,cell_materials,visible},scratch ? *scratch : local,
        workers,visitor ? nullptr : &target,visitor,context);
}
}
