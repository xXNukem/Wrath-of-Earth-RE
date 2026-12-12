#include "render/level_renderer.h"
#include "render/walls/wall_pass.h"
#include "render/planes/horizontal_planes.h"
#include "render/level_assets.h"
#include "resources/hud_bank.h"
#include "render/panels/level_panels.h"
#include "render/sprites/level_sprites.h"
#ifdef WOE_GPU
#include "integration/gpu_scene.h"
#endif
#include "render/sprites/sprite_raster.h"

#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/indexed_columns.h>
#include <vortex/render/first_person/planes/grid_planes.h>
#include <vortex/render/first_person/render_workers.h>
#include <stdexcept>

namespace woe {
using namespace vortex;
struct LevelRenderer::State {
    const LevelAssets& assets;
    LevelSprites level_sprites;
    LevelPanels panels;
    CameraPose initial_pose;
    first_person::RenderWorkers workers;

    Viewport view;
    VisitedCells visited;
    SonarCells sonarCells;
    WallTraceScratch wallScratch;
    std::optional<WallTarget> wallTarget;
    SpriteScratch sprite_scratch;
    first_person::GridPlaneScratch planeScratch;
    first_person::IndexedColumns columns;
    std::vector<SecondaryColumn> secondary=std::vector<SecondaryColumn>(view.width());
    WallFrame geometry{{},std::vector<WallHit>(view.width()),{}};
#ifdef WOE_GPU
    std::unique_ptr<GpuScene> gpu;
#endif
    ColumnRay trace_pose(CameraPose pose, WallFrame& frame) {
        const auto forward = trace_walls(assets.level, assets.camera, assets.slopes, pose, view, workers, visited, secondary, frame, wallScratch);
        const auto& hit = frame.hits[view.width()/2];
        wallTarget.reset();
        if (hit.kind && static_cast<unsigned>(hit.depth) <= 0x10000) {
            unsigned side;
            switch (hit.face) {
            case gridMinX: side = 0; break;
            case gridMaxY: side = 1; break;
            case gridMinY: side = 2; break;
            case gridMaxX: side = 3; break;
            default: throw std::logic_error("Invalid use face");
            }
            wallTarget = WallTarget{hit.x, hit.y, side};
        }
        return forward;
    }

    State(const LevelAssets& data, unsigned threads, Viewport viewport)
        : assets(data), level_sprites(data.level,data.commonBank->sprites), initial_pose(initial_camera_pose(data.level)),
          workers(threads), view(viewport) {}

    const SpriteColumns& objects(CameraPose pose,ColumnRay forward,Shading shading,
                                 const std::vector<WallHit>& hits,const SpriteBatch* override,std::uint64_t ticks) {
        panels.useTarget.reset();
        panels.candidates.clear();
        panels.centeredPanels.clear();
        panels.centeredCells.clear();
        if(override) return sprite_spans(*override,pose,forward,assets.shade_tables,view,shading,hits,sprite_scratch);
        return panels.prepare(assets,visited,level_sprites.visible(visited,assets.level,assets.items,ticks),pose,forward,view,shading,hits,sprite_scratch);
    }

    void prepare_columns(const std::vector<WallHit>& hits,const ShadeTables* shades,const SpriteColumns& objects) {
        using Surface=first_person::IndexedColumnSurface;
        const auto samples=[&](unsigned slot,const IndexedTexture& texture,unsigned offset,int count,
                               std::optional<unsigned> table) {
            // Each slot has the identity translation followed by the sixteen DOS shade tables.
            return first_person::ColumnSamples{slot*17u+(table ? 1+*table : 0),offset,
                texture.indices.data()+offset,count,table ? shades->translation(*table) : nullptr};
        };
        columns.prepare(view.width(),view.height(),[&](int x){return secondary[x].count;},
            [&](int x,unsigned i)->std::optional<Surface> {
                const auto surface=resolve_secondary(assets.level,assets.textures,shades,secondary[x].hits[i],hits[x],view);
                if (!surface) return {};
                auto span=surface->span;
                const auto source=samples(surface->slot,surface->texture,span.offset,16,surface->shade);
                span.offset=0;
                return Surface{source,span,{}};
            },[&](int x)->std::optional<Surface> {
                const auto& hit=hits[x];
                if (!hit.kind) return {};
                const auto table=shades ? shades->wall_table(hit.shade_attribute,hit.scale/view.scale) : std::nullopt;
                const auto spans=primary_spans(hit,view);
                return Surface{samples(hit.slot,require_texture(assets.textures,hit.slot),64*hit.column,64,table),
                               spans[0],spans[1],shades!=nullptr};
            },objects);
    }

    void prepare_scene(CameraPose pose,Shading shading,const SpriteBatch* sprites,LevelObjects families,
                       std::uint64_t ticks,WallFrame& frame,PlaneVisitor visitor=nullptr,void* context=nullptr) {
        const auto* shades=shading==Shading::original_static ? &assets.shade_tables : nullptr;
        const auto forward=trace_pose(pose,frame);
        render_horizontal_planes(assets.planes,assets.level,assets.textures,assets.sky,pose,forward,visited,
                                 workers,frame,visitor,context,shades,&planeScratch);
        std::optional<SpriteBatch> isolated;
        if (families==LevelObjects::sprites_only && !sprites) {
            isolated.emplace(level_sprites.visible(visited,assets.level,assets.items,ticks));
            sprites=&*isolated;
        }
        prepare_columns(frame.hits,shades,objects(pose,forward,shading,frame.hits,sprites,ticks));
    }

    WallFrame render(CameraPose pose, Shading shading, const SpriteBatch* sprites,LevelObjects families,std::uint64_t ticks);
};

LevelRenderer::LevelRenderer(const LevelAssets& assets, unsigned threads, int scale)
    : state_(std::make_unique<State>(assets, threads, Viewport(scale))) {}

std::optional<std::size_t> LevelRenderer::door_target() const { return state_->panels.useTarget; }

const SonarCells& LevelRenderer::sonar_visibility(CameraPose pose) {
    auto& s=*state_;
    // A7=01h for traversed space and 80h for directly hit walls. The DOS
    // sonar always samples the original columns, independent of display scale.
    trace_walls(s.assets.level,s.assets.camera,s.assets.slopes,pose,Viewport{},s.workers,
                s.visited,s.secondary,s.geometry,s.wallScratch);
    for (unsigned i=0;i<s.sonarCells.size();++i)
        s.sonarCells[i]=s.visited[i].load(std::memory_order_relaxed);
    for (const auto& hit:s.geometry.hits)
        if (hit.kind) s.sonarCells.set(128*hit.y+hit.x);
    return s.sonarCells;
}

const std::vector<SightCandidate>& LevelRenderer::sight_candidates() const { return state_->panels.candidates; }

std::optional<HudContact> LevelRenderer::hud_contact() const { return state_->panels.contact; }

UseTargets LevelRenderer::use_targets() const { return {door_target(), state_->wallTarget, state_->panels.centeredPanels,0xff,state_->panels.centeredCells}; }

LevelRenderer::~LevelRenderer() = default;

void LevelRenderer::prepare_level(const LevelContents& next) {
    auto& s=*state_;
    LevelSprites sprites(next.level,s.assets.commonBank->sprites);
    const auto arrival=next.level.start_pose();
#ifdef WOE_GPU
    if (s.gpu) s.gpu->replace_materials(next.textures,next.sky);
#endif
    s.sprite_scratch={};
    s.panels={};
    s.wallTarget.reset();
    s.sonarCells.reset();
    s.level_sprites=std::move(sprites);
    s.initial_pose=arrival;
}

WallFrame LevelRenderer::render(std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites,LevelObjects families,std::uint64_t ticks) {
    return state_->render(view.value_or(state_->initial_pose), shading, sprites,families,ticks);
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

void LevelRenderer::render_gpu(SDL_GPUTexture* target,std::optional<CameraPose> view, Shading shading, const SpriteBatch* sprites,std::uint64_t ticks) {
    auto& s=*state_;
    if (!s.gpu) throw std::logic_error("GPU scene is uninitialized");
    auto pose=view.value_or(s.initial_pose);
    s.gpu->begin();
    s.prepare_scene(pose,shading,sprites,LevelObjects::all,ticks,s.geometry,
                    gpu::IndexedGridScene::planeInterval,&s.gpu->planes());
    s.gpu->draw(target,s.columns);
}
#endif

WallFrame LevelRenderer::State::render(CameraPose pose, Shading shading, const SpriteBatch* sprites,LevelObjects families,std::uint64_t ticks) {
    WallFrame frame{std::vector<std::uint32_t>(view.width()*view.height(),packOpaqueRgb(0,0,0)), std::vector<WallHit>(view.width()),
                    std::vector<std::uint8_t>(view.width()*view.horizon())};
    prepare_scene(pose,shading,sprites,families,ticks,frame);
    if (!columns.compose(workers,assets.planes.colors,frame.pixels))
        throw std::logic_error("Invalid indexed scene columns");
    return frame;
}
}
