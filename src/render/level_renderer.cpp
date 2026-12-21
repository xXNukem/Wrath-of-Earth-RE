#include "render/level_renderer.h"
#include "render/lighting/scene.h"
#include "render/walls/primary_walls.h"
#include "render/planes/horizontal_planes.h"
#include "render/level_assets.h"
#include "resources/hud_bank.h"
#include "resources/texture_library.h"
#include "world/level_script.h"
#include "render/panels/level_panels.h"
#include "render/sprites/level_sprites.h"
#ifdef WOE_GPU
#include "integration/gpu_scene.h"
#endif
#include "render/sprites/sprite_raster.h"

#include <vortex/core/graphics/indexed_patches.h>
#include <vortex/render/first_person/render_workers.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace woe {
namespace {
struct SceneTimer {
    using Clock = std::chrono::steady_clock;
    SceneTiming* out;
    Clock::time_point last = out ? Clock::now() : Clock::time_point{};
    void mark(double SceneTiming::*field) {
        if (!out) return;
        const auto now = Clock::now();
        out->*field = std::chrono::duration<double,std::milli>(now-last).count();
        last = now;
    }
};
}
namespace first_person = vortex::first_person;
struct LevelRenderer::State {
    const LevelAssets& assets;
    LevelSprites level_sprites;
    LevelPanels panels;
    bool dynamicLighting{};
    std::uint32_t weaponGain{};
    std::unique_ptr<vdl::Scene> lightScene;
    CameraPose initial_pose;
    first_person::RenderWorkers workers;

    Viewport view;
    VisitedCells visited;
    SonarCells sonarCells;
    vortex::IndexedPatches<IndexedTexture, TexturePatch> patches;
    GridResources originalMaterials{assets.level,assets.textures};
    GridResources editedMaterials{assets.level, patches.edited()};
    std::vector<ColumnRay> rays;
    std::optional<WallTarget> wallTarget;
    // Display and DOS queries alternate every frame. Keep their column
    // allocations independent so the narrow trace cannot shrink the wide one.
    SpriteScratch sprite_scratch, querySprites;
    first_person::IndexedGridFrame grid, queryGrid;
    std::vector<WallHit> geometry;
#ifdef WOE_GPU
    std::unique_ptr<vortex::gpu::IndexedGridScene> gpu;
#endif
    first_person::GridTrace projection(CameraPose pose,const Viewport& target,std::vector<WallHit>& hits,vortex::IndexedLighting tables={}) {
        assets.camera.rays(pose,target,rays);
        return {wall_profile(target),wall_policy(assets.level,tables),assets.slopes.data(),assets.slopes.size(),
                rays,visited.data(),visited.size(),hits};
    }

    void select_target(const std::vector<WallHit>& hits) {
        const auto& hit=hits[hits.size()/2];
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
          workers(threads), view(std::move(viewport)) {}

    const GridResources& materials() {
        const auto translate = [](const TexturePatch& patch) {
            // 7732h copies the 16 strips backwards in both LIB pages.
            return vortex::IndexedPatch{patch.source, patch.destination,
                {int(patch.digit / 4) * 16, int(patch.digit % 4) * 16, 16, 16},
                {int(patch.y), 48 - int(patch.x), 16, 16}};
        };
#ifdef WOE_GPU
        const auto publish = [&](const TextureSlots& next, std::optional<std::size_t> changed) {
            if (gpu) replace_materials(*gpu, next, assets.sky, assets.shade_tables, changed);
        };
#else
        const auto publish = [](const TextureSlots&, std::optional<std::size_t>) {};
#endif
        return patches.update(assets.textures, 64, 64, assets.level.texture_patches(), translate, publish)
                   ? editedMaterials : originalMaterials;
    }

    enum class Pass { query, draw };
    first_person::IndexedGridView prepare_scene(CameraPose pose,Shading shading,const SpriteBatch* sprites,
                                               LevelObjects families,std::uint64_t ticks,std::vector<WallHit>& hits,
                                               const Viewport& target, Pass pass=Pass::query,
                                               SceneTiming* timing=nullptr) {
        const auto& resources=materials();
        auto lighting=resources.lighting(assets.shade_tables,shading)
            .withDepthScale(scene_focal_pixels,target.focal);
        if (timing) timing->lightingMs=0;
        if (pass == Pass::draw) weaponGain = 0;
        if (pass==Pass::draw && dynamicLighting && shading==Shading::original_static &&
            !assets.level.trial_exposure()) {
            const auto start=timing ? SceneTimer::Clock::now() : SceneTimer::Clock::time_point{};
            if (!lightScene) lightScene=std::make_unique<vdl::Scene>(assets,level_sprites.bank());
            // DOS row 2 contributes distance only. Spatial ambience and the
            // projectile stencil would otherwise impose a second, stepped base.
            lighting = lighting.withCells(nullptr, [](const void*, int, int) { return std::uint8_t{2}; })
                           .withRadiance(lightScene->update(resources.textures,pose,workers));
            weaponGain = lightScene->weapon_gain();
            if (timing) timing->lightingMs=std::chrono::duration<double,std::milli>(
                SceneTimer::Clock::now()-start).count();
        }
        const auto trace=projection(pose,target,hits,lighting);
        auto scene=grid_view(resources,assets.planes,assets.sky,pose,target,shading);
        const bool query=view.tables && !target.tables;
        auto& scratch=query ? querySprites : sprite_scratch;
        auto& frame=query ? queryGrid : grid;
        frame.prepare(workers,scene,trace,GridResources::walls(shading),
            [&](vortex::sprites::GridObjectView objects)->const SpriteColumns& {
                // IndexedGridFrame seeds the object camera from the wall profile.
                // Sprite rejection remains the original DOS policy at every FOV.
                objects.camera.nearDepth=scene_near_depth;
                select_target(objects.hits);
                const auto batch = sprites ? *sprites : level_sprites.visible(
                    visited, assets.level, assets.items, ticks, shading == Shading::infrared);
                if (!sprites && families==LevelObjects::all)
                    return panels.prepare(assets,visited,batch,pose,objects,scratch);
                panels={};
                return scratch.prepare(objects,actor_batch(batch.bank,batch.objects,pose));
            });
        return scene;
    }

    void render(CameraPose pose,Shading shading,const SpriteBatch* sprites,LevelObjects families,
                std::uint64_t ticks,std::vector<WallHit>& hits,std::vector<std::uint32_t>& pixels,
                std::vector<std::uint8_t>* mask=nullptr,SceneTiming* timing=nullptr,std::optional<CameraPose> queries={}) {
        SceneTimer timer{timing};
        const auto scene=prepare_scene(pose,shading,sprites,families,ticks,hits,view,Pass::draw,timing);
        timer.mark(&SceneTiming::prepareMs);
        if (!grid.render(workers,scene,pixels,mask))
            throw std::logic_error("Invalid indexed scene columns");
        timer.mark(&SceneTiming::renderMs);
        if (view.tables && !sprites && families==LevelObjects::all)
            prepare_scene(queries.value_or(pose),shading,nullptr,families,ticks,geometry,Viewport{});
        timer.mark(&SceneTiming::targetsMs);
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
    s.queryGrid.walls.trace(s.workers,trace,pose.x,pose.y);
    trace.publish(s.sonarCells);
    return s.sonarCells;
}

const std::vector<SightCandidate>& LevelRenderer::sight_candidates() const { return state_->panels.candidates; }

std::optional<HudContact> LevelRenderer::hud_contact() const { return state_->panels.contact; }

UseTargets LevelRenderer::use_targets(bool visibleOnly) const {
    const auto& panels = state_->panels;
    return {visibleOnly ? panels.visibleDoor : panels.useTarget, state_->wallTarget,
            visibleOnly ? panels.visiblePanels : panels.centeredPanels, 0xff, panels.centeredCells, {}, panels.speaker};
}

LevelRenderer::~LevelRenderer() = default;

unsigned LevelRenderer::threads() const { return state_->workers.threadCount(); }

void LevelRenderer::set_dynamic_lighting(bool enabled) {
    state_->dynamicLighting=enabled;
    if (!enabled) state_->weaponGain = 0;
}

const vdl::Scene* LevelRenderer::lighting_scene() const { return state_->lightScene.get(); }

std::uint32_t LevelRenderer::weapon_gain() const {
    return state_->weaponGain;
}

void LevelRenderer::inspect_lighting(const vdl::Diagnostics& options) {
    auto& s = *state_;
    if (!s.lightScene) s.lightScene = std::make_unique<vdl::Scene>(s.assets, s.level_sprites.bank());
    s.lightScene->inspect(options);
}

void LevelRenderer::configure(Viewport view) {
    const auto& assets=state_->assets;
    state_->view=assets.camera.calibrate(std::move(view),assets.planes);
}

void LevelRenderer::prepare_level(const LevelContents& next) {
    auto& s=*state_;
    const HudBank& bank = *s.assets.commonBank;
    LevelSprites sprites(next.level, bank.sprites);
    const auto arrival=next.level.start_pose();
#ifdef WOE_GPU
    if (s.gpu) replace_materials(*s.gpu,next.textures,next.sky,s.assets.shade_tables);
#endif
    s.lightScene.reset();
    s.weaponGain = 0;
    s.patches.clear();
    s.sprite_scratch={};
    s.querySprites={};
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

void LevelRenderer::prepare_targets(CameraPose pose, Shading shading, std::uint64_t ticks) {
    state_->prepare_scene(pose,shading,nullptr,LevelObjects::all,ticks,state_->geometry,
                          state_->view.tables ? Viewport{} : state_->view);
}

void LevelRenderer::render_into(std::vector<std::uint32_t>& pixels,CameraPose view,Shading shading,std::uint64_t ticks,SceneTiming* timing,std::optional<CameraPose> queries) {
    state_->render(view,shading,nullptr,LevelObjects::all,ticks,state_->geometry,pixels,nullptr,timing,queries);
}

WallFrame render_level_zero(const std::filesystem::path& directory, unsigned threads,
                            std::optional<CameraPose> view, Shading shading) {
    const auto assets = LevelAssets::load(directory);
    return LevelRenderer(assets,threads).render(view, shading);
}

#ifdef WOE_GPU
void LevelRenderer::initialize_gpu(SDL_GPUDevice* device) {
    auto& s=*state_;
    if (!device) { s.gpu.reset(); return; }
    auto scene=std::make_unique<vortex::gpu::IndexedGridScene>(device);
    replace_materials(*scene,s.materials().textures,s.assets.sky,s.assets.shade_tables);
    s.gpu=std::move(scene);
}

void LevelRenderer::render_gpu(SDL_GPUTexture* target,std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites,std::uint64_t ticks,SceneTiming* timing,std::optional<CameraPose> queries) {
    SceneTimer timer{timing};
    auto& s=*state_;
    if (!s.gpu) throw std::logic_error("GPU scene is uninitialized");
    auto pose=view.value_or(s.initial_pose);
    const auto scene=s.prepare_scene(pose,shading,sprites,LevelObjects::all,ticks,s.geometry,s.view,State::Pass::draw,timing);
    timer.mark(&SceneTiming::prepareMs);
    if (!s.gpu->render(target,s.grid,s.workers,scene)) throw std::runtime_error(SDL_GetError());
    timer.mark(&SceneTiming::renderMs);
    // Interaction, targeting and save playback keep the DOS cone even at wide FOV.
    if (s.view.tables && !sprites) prepare_targets(queries.value_or(pose),shading,ticks);
    timer.mark(&SceneTiming::targetsMs);
}
#endif
}
