#include <vortex/core/graphics/indexed_material.h>
#include "render/walls/primary_walls.h"
#include "render/walls/wall_pass.h"
#include "world/level.h"
#include "resources/shade_tables.h"
#include <vortex/render/first_person/render_workers.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace woe {
using namespace vortex;
namespace {


int face_offset(unsigned face) {
    switch (face) {
    case gridMinX: return 0;
    case gridMaxY: return 2;
    case gridMaxX: return 4;
    case gridMinY: return 6;
    default: throw std::logic_error("Invalid wall face");
    }
}

struct Batch {
    const Level& level;
    std::vector<int>& boundaries;
    Viewport view;
    std::vector<WallHit>& hits;
    VisitedCells& visited;
    std::vector<SecondaryColumn>& secondary;
};

bool trace(void* context, std::size_t column, const first_person::ProjectedCell& projected) {
    auto& batch = *static_cast<Batch*>(context);
    const auto& cell=projected.cell;
    if (cell.entryFaces) {
        const auto entry=projected.entry();
        secondary_crossing(batch.level,cell,entry.coordinate,entry.depth,
                           batch.boundaries[column],batch.secondary[column]);
    }
    const int kind = batch.level.attribute(cell.x, cell.y, 4);
    // Direct wall entries finish with A7=80h. Inset cells retain A7=1.
    if (kind != 1 && kind != 3)
        batch.visited[cell.y * 128 + cell.x].store(true, std::memory_order_relaxed);
    const auto shape=cell_shape(kind);
    if (!shape) return true;
    const auto contact=projected.surface(*shape);
    if (!contact) return true;
    const int appearance = batch.level.attribute(cell.x, cell.y, 3);
    const int slot = primary_wall_slot(batch.level, kind, appearance, contact->face);
    const auto crossing = contact->sample;
    const int depth = crossing.depth;
    int u = crossing.coordinate >> 10;
    if (contact->face == gridMinX || contact->face == gridMaxY) u = 63-u;
    int shade_x = cell.x, shade_y = cell.y;
    if (kind != 2) {
        shade_x += (contact->face == gridMaxX) - (contact->face == gridMinX);
        shade_y += (contact->face == gridMaxY) - (contact->face == gridMinY);
    }
    const auto a0 = batch.level.attribute(shade_x, shade_y, 0);
    batch.hits[column] = {cell.x, cell.y, kind, slot, u, depth,
                          batch.view.scale * 0x5b0000 / std::max(depth, 0x54b6), contact->face, a0};
    return false;
}
}

std::optional<first_person::GridCellShape> cell_shape(int kind) {
    if (kind==1 || kind==3) return first_person::GridCellShape::full;
    if (kind==2) return first_person::GridCellShape::quarterInset;
    return {};
}

int primary_wall_slot(const Level& level, int kind, unsigned appearance, unsigned face) {
    return level.primary_material(kind, appearance, face_offset(face));
}

ColumnRay trace_walls(const Level& level, const CameraProjection& camera, const GridSlopes& slopes,
                      CameraPose pose, Viewport view, vortex::first_person::RenderWorkers& workers,
                      VisitedCells& visited, std::vector<SecondaryColumn>& secondary, WallFrame& frame, WallTraceScratch& scratch) {
    auto& columns=scratch.columns;
    camera.rays(pose,view,columns);
    std::fill(frame.hits.begin(),frame.hits.end(),WallHit{});
    for (auto& cell : visited) cell.store(false, std::memory_order_relaxed);
    for (auto& column : secondary) column.count=0;
    first_person::projectGridColumns(slopes.data(),slopes.size(),pose.x,pose.y,columns,scratch.projections);
    scratch.boundaries.assign(view.width(),0);
    Batch batch{level,scratch.boundaries, view, frame.hits, visited, secondary};
    first_person::visitProjectedCells(workers,128,128,scratch.projections,scratch.rays,trace,&batch);
    return columns[view.width()/2];
}

void append_primary_spans(const WallHit& hit, Viewport view, const IndexedTexture& texture,
                          bool shaded, unsigned offset, std::vector<vortex::first_person::VerticalSpan>& spans) {
    const int size=hit.scale+view.scale, extent=std::min(size,view.horizon());
    const int divisor=size+(size<32*view.scale ? view.scale : 0), phase=size<32*view.scale ? 32 : 31;
    // Keep the prepared-span sampler; omit source-zero runs before translation.
    auto append=[&](first_person::VerticalSpan span,unsigned sourceBase) {
        if (!shaded) { spans.push_back(span); return; }
        first_person::appendMaskedSpan(spans,span,0,view.height(),[&](int sample) {
            return texture.wall(hit.column,sourceBase+sample)!=0;
        });
    };
    append({view.horizon()-extent,view.horizon(),view.horizon()-1,32*divisor-1-phase,32,divisor,offset},0);
    append({view.horizon(),view.horizon()+extent,view.horizon(),phase,32,divisor,offset+32},32);
}

PrimarySurface resolve_primary(const WallHit& hit,Viewport view,const TextureSlots& textures,const ShadeTables* shades) {
    return {require_texture(textures,hit.slot),
            shades ? shades->wall_table(hit.shade_attribute,hit.scale/view.scale) : std::nullopt};
}

void draw_primary_walls(const TextureSlots& textures, const PlaneTables& planes, Viewport view,
                        const ShadeTables* shades, first_person::RenderWorkers& workers, WallFrame& frame,
                        vortex::first_person::SpanBatch& batch,std::vector<std::uint32_t>& samples) {
    batch.reset();
    samples.clear();
    for (int x = 0; x < view.width(); ++x) {
        const auto& hit = frame.hits[x];
        if (!hit.kind) { batch.endColumn(); continue; }
        const auto [texture,table]=resolve_primary(hit,view,textures,shades);
        append_primary_spans(hit, view, texture, shades != nullptr, unsigned(samples.size()), batch.spans);
        batch.endColumn();
        const IndexedMaterial column{texture.indices.data()+64*hit.column,64,1,planes.colors.data(),
                                     table ? shades->translation(*table) : nullptr};
        const auto first=samples.size();
        samples.resize(first+64);
        column.write(samples.data()+first,64);
    }
    if (!workers.composeVerticalSpans(frame.pixels, view.width(), view.height(), batch.columns.data(),
                                      batch.spans.data(), batch.spans.size(), samples.data(), samples.size()))
        throw std::logic_error("Invalid primary wall spans");
}
}
