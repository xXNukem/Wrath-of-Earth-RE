#pragma once
#include "render/planes/horizontal_planes.h"
#include "render/walls/secondary_faces.h"
#include "render/sprites/sprite_raster.h"
#include <vortex/gpu/prepared_span_scene.h>
#include <vortex/gpu/overlay_pass.h>

namespace woe {
class GpuScene {
public:
    GpuScene(SDL_GPUDevice*,const TextureSlots&,const PlaneTables&,const Panorama&,Viewport,const ShadeTables&);
    ~GpuScene();
    void begin();
    void replace_materials(const TextureSlots&,const Panorama&);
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
    SDL_GPUDevice* device_;
    SDL_GPUTexture* indexTarget_{};
    vortex::gpu::OverlayPass resolve_;
    const PlaneTables& tables_;
    std::vector<int> margins_;
    vortex::ChannelTables channels_{};
    std::vector<vortex::first_person::VerticalSpan> primary_;
};
}
