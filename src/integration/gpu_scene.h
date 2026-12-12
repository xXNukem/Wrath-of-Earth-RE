#pragma once
#include "render/planes/horizontal_planes.h"
#include "render/walls/secondary_faces.h"
#include "render/sprites/sprite_raster.h"
#include <vortex/gpu/indexed_grid_scene.h>

namespace woe {
class GpuScene {
public:
    GpuScene(SDL_GPUDevice*,const TextureSlots&,const PlaneTables&,const Panorama&,Viewport,const ShadeTables&);
    void begin();
    void replace_materials(const TextureSlots&,const Panorama&);
    auto& planes() { return scene_; }
    void draw(SDL_GPUTexture*,const vortex::first_person::IndexedColumns&);
private:
    const ShadeTables& shades_;
    Viewport view_;
    vortex::gpu::IndexedGridScene scene_;
    const PlaneTables& tables_;
};
}
