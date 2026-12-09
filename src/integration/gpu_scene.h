#pragma once
#include "render/planes/horizontal_planes.h"
#include "render/walls/secondary_faces.h"
#include "render/sprites/sprite_raster.h"
#include <vortex/gpu/prepared_span_scene.h>

namespace woe {
class GpuScene {
public:
    GpuScene(SDL_GPUDevice*,const TextureSlots&,const PlaneTables&,const Panorama&,Viewport,const ShadeTables&);
    void begin();
    void replace_materials(const TextureSlots&,const PlaneTables&,const Panorama&);
    static void plane_interval(void*,const PlaneInterval&);
    void draw(SDL_GPUTexture*,const Level&,const std::vector<WallHit>&,const std::vector<SecondaryColumn>&, Shading,const SpriteColumns&);
private:
    using Handle=vortex::gpu::MaterialHandle;
    struct Surfaces { Handle floor{},ceiling{},wall{}; };
    const TextureSlots& textures_;
    const ShadeTables& shades_;
    Viewport view_;
    vortex::gpu::PreparedSpanScene scene_;
    std::vector<std::array<Surfaces,17>> surfaces_; // Identity followed by static tables 0..15.
    Handle sky_,fill_,spritePalette_;
    std::vector<vortex::first_person::VerticalSpan> primary_;
};
}
