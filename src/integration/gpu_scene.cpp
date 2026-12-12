#include "integration/gpu_scene.h"
#include "render/walls/wall_pass.h"
#include "world/level.h"
#include "resources/shade_tables.h"
#include "resources/panorama.h"
#include <vortex/core/graphics/color.h>
#include <stdexcept>

namespace woe {
using namespace vortex;
namespace {
void check(bool valid) {
    if (!valid) throw std::runtime_error(SDL_GetError());
}
}

GpuScene::GpuScene(SDL_GPUDevice* device,const TextureSlots& textures,const PlaneTables& tables,
                   const Panorama& sky,Viewport view,const ShadeTables& shades)
    : shades_(shades),view_(view),scene_(device),tables_(tables) {
    replace_materials(textures,sky);
}

void GpuScene::replace_materials(const TextureSlots& textures,const Panorama& sky) {
    check(scene_.replace(textures.size(),17,[&](auto slot,unsigned variant)->std::optional<IndexedMaterial> {
        if (!textures[slot]) return {};
        return IndexedMaterial{textures[slot]->indices.data(),64,64,nullptr,
                               variant ? shades_.translation(variant-1) : nullptr};
    },{sky.pixels().data(),Panorama::stride,scene_height/2,nullptr},255));
}

void GpuScene::begin() {
    check(scene_.beginFrame(view_.width(),view_.height()));
}

void GpuScene::draw(SDL_GPUTexture* target,const first_person::IndexedColumns& columns) {
    check(scene_.submit(target,columns,tables_.colors));
}
}
