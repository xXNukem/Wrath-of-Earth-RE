#include "render/level_renderer.h"
#include "render/walls/wall_pass.h"
#include "render/planes/horizontal_planes.h"
#include "render/level_assets.h"
#include "render/sprites/level_sprites.h"
#ifdef WOE_GPU
#include "integration/gpu_scene.h"
#endif
#include "render/sprites/sprite_raster.h"

#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/planes/grid_planes.h>
#include <vortex/render/first_person/render_workers.h>
#include <stdexcept>

namespace woe {
using namespace vortex;
struct LevelRenderer::State {
    const LevelAssets& assets;
    LevelSprites level_sprites;
    CameraPose initial_pose;
    first_person::RenderWorkers workers;

    Viewport view;
    VisitedCells visited;
    WallTraceScratch wallScratch;
    SpriteScratch sprite_scratch;
    first_person::GridPlaneScratch planeScratch;
    first_person::SpanBatch spans;
    std::vector<std::uint32_t> samples;
    std::vector<SecondaryColumn> secondary=std::vector<SecondaryColumn>(view.width());
    WallFrame geometry{{},std::vector<WallHit>(view.width()),{}};
#ifdef WOE_GPU
    std::unique_ptr<GpuScene> gpu;
#endif
    ColumnRay trace_pose(CameraPose pose, WallFrame& frame) {
        return trace_walls(assets.level, assets.camera, assets.slopes, pose, view, workers, visited, secondary, frame, wallScratch);
    }

    State(const LevelAssets& data, unsigned threads, Viewport viewport)
        : assets(data), level_sprites(data.level), initial_pose(initial_camera_pose(data.level)),
          workers(threads), view(viewport) {}

    WallFrame render(CameraPose pose, Shading shading, const SpriteBatch* sprites);
};

LevelRenderer::LevelRenderer(const LevelAssets& assets, unsigned threads, int scale)
    : state_(std::make_unique<State>(assets, threads, Viewport(scale))) {}

LevelRenderer::~LevelRenderer() = default;

WallFrame LevelRenderer::render(std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites) {
    return state_->render(view.value_or(state_->initial_pose), shading, sprites);
}

WallFrame render_level_zero(const std::filesystem::path& directory, unsigned threads,
                            std::optional<CameraPose> view, Shading shading) {
    const auto assets = LevelAssets::load(directory);
    return LevelRenderer(assets,threads).render(view, shading);
}

#ifdef WOE_GPU
void LevelRenderer::initialize_gpu(SDL_GPUDevice* device) {
    auto& s=*state_;
    s.gpu=std::make_unique<GpuScene>(device,s.assets.textures,s.assets.planes,s.assets.sky,s.view,s.assets.shade_tables);
}

void LevelRenderer::render_gpu(SDL_GPUTexture* target,std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites) {
    auto& s=*state_;
    if (!s.gpu) throw std::logic_error("GPU scene is uninitialized");
    auto pose=view.value_or(s.initial_pose);
    auto forward=s.trace_pose(pose,s.geometry);
    s.gpu->begin();
    render_horizontal_planes(s.assets.planes,s.assets.level,s.assets.textures,s.assets.sky,pose,forward,s.visited,
                             s.workers,s.geometry,GpuScene::plane_interval,s.gpu.get(),
                             shading == Shading::original_static ? &s.assets.shade_tables : nullptr, &s.planeScratch);
    const auto batch = sprites ? *sprites : s.level_sprites.visible(s.visited);
    s.gpu->draw(target,s.assets.level,s.geometry.hits,s.secondary,shading,
                sprite_spans(batch,pose,forward,s.assets.shade_tables,s.view,shading,s.geometry.hits,s.sprite_scratch));
}
#endif

WallFrame LevelRenderer::State::render(CameraPose pose, Shading shading, const SpriteBatch* sprites) {
    const auto* shades = shading == Shading::original_static ? &assets.shade_tables : nullptr;
    WallFrame frame{std::vector<std::uint32_t>(view.width()*view.height(),packOpaqueRgb(0,0,0)), std::vector<WallHit>(view.width()),
                    std::vector<std::uint8_t>(view.width()*view.horizon())};
    const auto forward=trace_pose(pose,frame);
    render_horizontal_planes(assets.planes, assets.level, assets.textures, assets.sky, pose, forward, visited, workers, frame, nullptr, nullptr, shades, &planeScratch);
    compose_secondary(assets.level,assets.textures,assets.planes.colors,secondary,workers,frame,shades,spans,samples);
    draw_primary_walls(assets.textures, assets.planes, view, shades, workers, frame,spans,samples);
    const auto batch = sprites ? *sprites : level_sprites.visible(visited);
    if (!batch.objects.empty())
        draw_sprites(batch, pose, forward, assets.shade_tables, assets.planes.colors, workers, view, shading, frame,&spans,&sprite_scratch);
    return frame;
}
}
