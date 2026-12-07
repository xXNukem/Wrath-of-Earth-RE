#pragma once
#include "game/secondary_faces.h"
#include "game/sprite_raster.h"
#include <vortex/gpu/materials.h>

namespace woe {
class GpuScene {
public:
    GpuScene(SDL_GPUDevice*,const TextureSlots&,const PlaneTables&,const Panorama&,Viewport,const ShadeTables&);
    void begin(CameraPose);
    static void plane_interval(void*,const PlaneInterval&);
    void draw(SDL_GPUTexture*,const Level&,const std::vector<WallHit>&,const std::vector<SecondaryColumn>&, Shading,const SpriteColumns&);
private:
    SDL_GPUDevice* device_;
    const TextureSlots& textures_;
    const ShadeTables& shades_;
    vortex::gpu::Materials planeAtlas_,wallAtlas_;
    vortex::gpu::Planes planes_;
    vortex::gpu::Walls walls_;
    Viewport view_;
    unsigned skyOrigin_{};
    std::vector<std::vector<vortex::gpu::HorizontalSpan>> rows_;
    std::vector<vortex::gpu::HorizontalSpan> horizontal_;
    std::vector<vortex::first_person::VerticalSpan> vertical_;
    std::vector<vortex::first_person::ColumnSpans> ranges_;
};
}
