#include "render/grid_resources.h"
#include "render/walls/primary_walls.h"
#include "resources/shade_tables.h"
#include "world/level.h"

#include <cstdint>

namespace woe {
vortex::IndexedLighting GridResources::lighting(const ShadeTables& tables, Shading shading) const {
    if (shading == Shading::infrared) {
        return tables.lighting(true).withCells(&level, [](const void* ctx, int x, int y) {
            return static_cast<std::uint8_t>(static_cast<const Level*>(ctx)->attribute(x,y,5) >> 4);
        });
    }
    level.prepare_lighting();
    return tables.lighting().withCells(&level, [](const void* ctx, int x, int y) {
        return static_cast<const Level*>(ctx)->scene_light(x,y);
    });
}

vortex::IndexedMaterial GridResources::image(const void* context,unsigned slot) {
    const auto& textures=static_cast<const GridResources*>(context)->textures;
    const auto& image = require_texture(textures, slot);
    return {image.indices.data(), 64, 64, nullptr, nullptr, -1, false, image.mask()};
}

vortex::first_person::GridWallStyle GridResources::walls(Shading shading) {
    const bool shaded = shading != Shading::unshaded;
    return {[](const void* ctx,const vortex::first_person::GridBandHit& hit) {
        const auto& level=static_cast<const GridResources*>(ctx)->level;
        const auto selector=level.attribute(hit.cell%128,hit.cell/128,8);
        return unsigned(level.secondary_material(selector,face_offset(hit.face)));
    },shaded,shaded};
}
}
