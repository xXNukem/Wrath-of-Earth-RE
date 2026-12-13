#include "render/grid_resources.h"
#include "render/walls/primary_walls.h"
#include "world/level.h"

namespace woe {
using namespace vortex;

IndexedMaterial GridResources::image(const void* context,unsigned slot) {
    const auto& textures=static_cast<const GridResources*>(context)->textures;
    return {require_texture(textures,slot).indices.data(),64,64,nullptr};
}

first_person::GridWallStyle GridResources::walls(Shading shading) {
    const bool shaded=shading==Shading::original_static;
    return {[](const void* ctx,const first_person::GridBandHit& hit) {
        const auto& level=static_cast<const GridResources*>(ctx)->level;
        const auto selector=level.attribute(hit.cell%128,hit.cell/128,8);
        return unsigned(level.secondary_material(selector,face_offset(hit.face)));
    },shaded,shaded};
}
}
