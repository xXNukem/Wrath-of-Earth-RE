#include "render/level_renderer.h"
#include "render/walls/primary_walls.h"
#include "render/planes/horizontal_planes.h"
#include "render/level_assets.h"
#include "resources/hud_bank.h"
#include "render/panels/level_panels.h"
#include "render/sprites/level_sprites.h"
#ifdef WOE_GPU
#include "integration/gpu_scene.h"
#endif
#include "render/sprites/sprite_raster.h"

#include <vortex/render/first_person/render_workers.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace woe {
namespace first_person = vortex::first_person;
struct LevelRenderer::State {
    const LevelAssets& assets;
    LevelSprites level_sprites;
    LevelPanels panels;
    CameraPose initial_pose;
    first_person::RenderWorkers workers;

    Viewport view;
    VisitedCells visited;
    SonarCells sonarCells;
    GridResources resources{assets.level,assets.textures};
    std::vector<ColumnRay> rays;
    std::optional<WallTarget> wallTarget;
    SpriteScratch sprite_scratch;
    first_person::IndexedGridFrame grid;
    std::vector<WallHit> geometry;
#ifdef WOE_GPU
    std::unique_ptr<vortex::gpu::IndexedGridScene> gpu;
#endif
    first_person::GridTrace projection(CameraPose pose,Viewport target,std::vector<WallHit>& hits,vortex::IndexedLighting tables={}) {
        assets.camera.rays(pose,target,rays);
        return {wall_profile(target),wall_policy(assets.level,tables),assets.slopes.data(),assets.slopes.size(),
                rays,visited.data(),visited.size(),hits};
    }

    void select_target(const std::vector<WallHit>& hits) {
        const auto& hit=hits[view.width()/2];
        wallTarget.reset();
        if (hit.kind && static_cast<unsigned>(hit.depth) <= 0x10000) {
            // Interaction sides and material offsets order the last two faces differently.
            unsigned side;
            switch (hit.face) {
            case vortex::gridMinX: side = 0; break;
            case vortex::gridMaxY: side = 1; break;
            case vortex::gridMinY: side = 2; break;
            case vortex::gridMaxX: side = 3; break;
            default: throw std::logic_error("Invalid use face");
            }
            wallTarget = WallTarget{hit.x, hit.y, side};
        }
    }

    State(const LevelAssets& data, unsigned threads, Viewport viewport)
        : assets(data), level_sprites(data.level,data.commonBank->sprites), initial_pose(initial_camera_pose(data.level)),
          workers(threads), view(viewport) {}

    first_person::IndexedGridView prepare_scene(CameraPose pose,Shading shading,const SpriteBatch* sprites,
                                               LevelObjects families,std::uint64_t ticks,std::vector<WallHit>& hits) {
        const auto trace=projection(pose,view,hits,resources.lighting(assets.shade_tables,shading));
        auto scene=grid_view(resources,assets.planes,assets.sky,pose,view,shading);
        grid.prepare(workers,scene,trace,GridResources::walls(shading),
            [&](const vortex::sprites::GridObjectView& objects)->const SpriteColumns& {
                select_target(objects.hits);
                const auto batch = sprites ? *sprites : level_sprites.visible(
                    visited, assets.level, assets.items, ticks, shading == Shading::infrared);
                if (!sprites && families==LevelObjects::all)
                    return panels.prepare(assets,visited,batch,pose,objects,sprite_scratch);
                panels={};
                return sprite_scratch.prepare(objects,actor_batch(batch.bank,batch.objects,pose));
            });
        return scene;
    }

    void render(CameraPose pose,Shading shading,const SpriteBatch* sprites,LevelObjects families,
                std::uint64_t ticks,std::vector<WallHit>& hits,std::vector<std::uint32_t>& pixels,
                std::vector<std::uint8_t>* mask=nullptr) {
        const auto scene=prepare_scene(pose,shading,sprites,families,ticks,hits);
        if (!grid.render(workers,scene,pixels,mask))
            throw std::logic_error("Invalid indexed scene columns");
    }
};

LevelRenderer::LevelRenderer(const LevelAssets& assets, unsigned threads, int scale)
    : state_(std::make_unique<State>(assets, threads, Viewport(scale))) {}

std::optional<std::size_t> LevelRenderer::door_target() const { return state_->panels.useTarget; }

const SonarCells& LevelRenderer::sonar_visibility(CameraPose pose) {
    auto& s=*state_;
    // A7=01h for traversed space and 80h for directly hit walls. The DOS
    // sonar always samples the original columns, independent of display scale.
    const auto trace=s.projection(pose,Viewport{},s.geometry);
    s.grid.walls.trace(s.workers,trace,pose.x,pose.y);
    trace.publish(s.sonarCells);
    return s.sonarCells;
}

const std::vector<SightCandidate>& LevelRenderer::sight_candidates() const { return state_->panels.candidates; }

std::optional<HudContact> LevelRenderer::hud_contact() const { return state_->panels.contact; }

UseTargets LevelRenderer::use_targets() const {
    const auto& panels = state_->panels;
    return {panels.useTarget, state_->wallTarget, panels.centeredPanels, 0xff, panels.centeredCells, {}};
}

LevelRenderer::~LevelRenderer() = default;

void LevelRenderer::prepare_level(const LevelContents& next) {
    auto& s=*state_;
    const HudBank& bank = *s.assets.commonBank;
    LevelSprites sprites(next.level, bank.sprites);
    const auto arrival=next.level.start_pose();
#ifdef WOE_GPU
    if (s.gpu) replace_materials(*s.gpu,next.textures,next.sky,s.assets.shade_tables);
#endif
    s.sprite_scratch={};
    s.panels={};
    s.wallTarget.reset();
    s.sonarCells.reset();
    s.level_sprites=std::move(sprites);
    s.initial_pose=arrival;
}

WallFrame LevelRenderer::render(std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites,LevelObjects families,std::uint64_t ticks) {
    WallFrame frame;
    state_->render(view.value_or(state_->initial_pose),shading,sprites,families,ticks,
                   frame.hits,frame.pixels,&frame.ceiling_zero);
    return frame;
}

void LevelRenderer::render_into(std::vector<std::uint32_t>& pixels,CameraPose view,Shading shading,std::uint64_t ticks) {
    state_->render(view,shading,nullptr,LevelObjects::all,ticks,state_->geometry,pixels);
}

WallFrame render_level_zero(const std::filesystem::path& directory, unsigned threads,
                            std::optional<CameraPose> view, Shading shading) {
    const auto assets = LevelAssets::load(directory);
    return LevelRenderer(assets,threads).render(view, shading);
}

#ifdef WOE_GPU
void LevelRenderer::initialize_gpu(SDL_GPUDevice* device) {
    auto& s=*state_;
    auto scene=std::make_unique<vortex::gpu::IndexedGridScene>(device);
    replace_materials(*scene,s.assets.textures,s.assets.sky,s.assets.shade_tables);
    s.gpu=std::move(scene);
}

void LevelRenderer::render_gpu(SDL_GPUTexture* target,std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites,std::uint64_t ticks) {
    auto& s=*state_;
    if (!s.gpu) throw std::logic_error("GPU scene is uninitialized");
    auto pose=view.value_or(s.initial_pose);
    const auto scene=s.prepare_scene(pose,shading,sprites,LevelObjects::all,ticks,s.geometry);
    if (!s.gpu->render(target,s.grid,s.workers,scene)) throw std::runtime_error(SDL_GetError());
}
#endif
}
