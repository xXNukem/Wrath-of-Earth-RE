#include "integration/gpu_scene.h"
#include "geometry/viewport.h"
#include "resources/shade_tables.h"
#include "resources/panorama.h"

#include <cstddef>
#include <optional>
#include <stdexcept>

namespace woe {
void replace_materials(vortex::gpu::IndexedGridScene& scene,const TextureSlots& textures,
                       const Panorama& sky,const ShadeTables& shades,std::optional<std::size_t> changed) {
    if (!scene.replace(textures.size(),shades.lighting(),[&](auto slot)->std::optional<vortex::IndexedMaterial> {
        if (!textures[slot]) return {};
        return vortex::IndexedMaterial{textures[slot]->indices.data(), 64, 64, nullptr, nullptr, -1, false,
                                       textures[slot]->mask()};
    },{sky.pixels().data(),Panorama::stride,scene_height/2,nullptr},255,0,changed))
        throw std::runtime_error(SDL_GetError());
}
}
