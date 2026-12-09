#include "integration/gpu_scene.h"
#include "render/walls/wall_pass.h"
#include "world/level.h"
#include "resources/shade_tables.h"
#include "resources/panorama.h"
#include <stdexcept>

namespace woe {
using namespace vortex;
namespace {
unsigned variant(std::optional<unsigned> table) { return table ? 1 + *table : 0; }

void check(bool valid) {
    if (!valid) throw std::runtime_error(SDL_GetError());
}
}

GpuScene::GpuScene(SDL_GPUDevice* device,const TextureSlots& textures,const PlaneTables& tables,
                   const Panorama& sky,Viewport view,const ShadeTables& shades)
    : textures_(textures),shades_(shades),view_(view),scene_(device),surfaces_(textures.size()) {
    refresh_palette(tables,sky);
}

void GpuScene::refresh_palette(const PlaneTables& tables,const Panorama& sky) {
    // Handle zero denotes a missing source. The engine rejects references to it.
    std::vector<gpu::SpanMaterial> catalog(1);
    auto add=[&](gpu::SpanMaterial source) {
        catalog.push_back(source);
        return catalog.size()-1;
    };
    for (std::size_t slot=0;slot<textures_.size();++slot) {
        if (!textures_[slot]) continue;
        for (unsigned v=0;v<surfaces_[slot].size();++v) {
            IndexedMaterial material{textures_[slot]->indices.data(),64,64,tables.colors.data(),
                                     v ? shades_.translation(v-1) : nullptr};
            auto& surfaces=surfaces_[slot][v];
            surfaces.wall=add(gpu::IndexedBlock{material});
            surfaces.floor=add(gpu::IndexedTile{material});
            material.key=0;
            surfaces.ceiling=add(gpu::IndexedTile{material});
        }
    }
    const std::uint8_t fillIndex=255;
    sky_=add(gpu::IndexedTile{{sky.pixels().data(),Panorama::stride,scene_height/2,tables.colors.data()}});
    fill_=add(gpu::IndexedTile{{&fillIndex,1,1,tables.colors.data()}});
    spritePalette_=add(gpu::ColorBlock{tables.colors.data(),tables.colors.size()});
    check(scene_.replaceMaterials(catalog));
}

void GpuScene::begin() {
    check(scene_.beginFrame(view_.width(),view_.height()));
}

void GpuScene::plane_interval(void* context,const PlaneInterval& interval) {
    auto& scene=*static_cast<GpuScene*>(context);
    const auto v=variant(interval.shadeTable);
    const auto ceiling=interval.ceilingSlot<0 ? scene.fill_ : scene.surfaces_.at(interval.ceilingSlot).at(v).ceiling;
    const auto floor=interval.floorSlot<0 ? scene.fill_ : scene.surfaces_.at(interval.floorSlot).at(v).floor;
    const int top=scene.view_.horizon()-1-interval.row,bottom=scene.view_.horizon()+interval.row;
    scene.scene_.row(top).push_back({interval.begin,interval.end,interval.begin,
                                     ceiling,scene.sky_,interval.uv,interval.skyUV});
    scene.scene_.row(bottom).push_back({interval.begin,interval.end,interval.begin,
                                        floor,{},interval.uv,{}});
}

void GpuScene::draw(SDL_GPUTexture* target,const Level& level,const std::vector<WallHit>& hits,
                    const std::vector<SecondaryColumn>& columns, Shading shading,const SpriteColumns& sprites) {
    const bool shaded=shading==Shading::original_static;
    for (int x=0;x<view_.width();++x) {
        const auto& hit=hits[x];
        for (unsigned i=0;i<columns[x].count;++i) {
            const auto surface=resolve_secondary(level,textures_,shaded ? &shades_ : nullptr,
                                                 columns[x].hits[i],hit,view_);
            if (surface) scene_.appendColumnSpan(x,surfaces_.at(surface->slot).at(variant(surface->shade)).wall,
                                                 surface->span);
        }
        if (hit.kind) {
            const auto [texture,table]=resolve_primary(hit,view_,textures_,shaded ? &shades_ : nullptr);
            const auto material=surfaces_.at(hit.slot).at(variant(table)).wall;
            primary_.clear();
            append_primary_spans(hit,view_,texture,shaded,hit.column*64,primary_);
            for (const auto& span:primary_) scene_.appendColumnSpan(x,material,span);
        }
        if (!sprites.empty())
            for (const auto& span:sprites[x]) scene_.appendColumnSpan(x,spritePalette_,span);
    }
    check(scene_.submit(target));
}
}
