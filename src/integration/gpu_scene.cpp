#include "integration/gpu_scene.h"
#include "geometry/viewport.h"
#include "resources/shade_tables.h"
#include "resources/panorama.h"

#include <optional>
#include <stdexcept>

namespace woe {
void replace_materials(vortex::gpu::IndexedGridScene& scene,const TextureSlots& textures,
                       const Panorama& sky,const ShadeTables& shades) {
    if (!scene.replace(textures.size(),shades.lighting(),[&](auto slot)->std::optional<vortex::IndexedMaterial> {
        if (!textures[slot]) return {};
        return vortex::IndexedMaterial{textures[slot]->indices.data(),64,64,nullptr};
    },{sky.pixels().data(),Panorama::stride,scene_height/2,nullptr},255))
        throw std::runtime_error(SDL_GetError());
}
}
