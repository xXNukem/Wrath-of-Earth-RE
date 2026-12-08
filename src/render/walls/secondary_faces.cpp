#include <vortex/core/graphics/indexed_material.h>
#include "render/walls/secondary_faces.h"
#include "world/level.h"
#include "resources/shade_tables.h"
#include "resources/normal_palette.h"
#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/render_workers.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace woe {
using namespace vortex;
void secondary_crossing(const Level& level, const RayCellInterval& cell, std::uint16_t fraction,
                        int depth, int& boundary, SecondaryColumn& column) {
    if (!cell.entryFaces) return;
    const int x_step = (cell.entryFaces & gridMinX) ? 1 : (cell.entryFaces & gridMaxX) ? -1 : 0;
    const int y_step = (cell.entryFaces & gridMinY) ? 1 : (cell.entryFaces & gridMaxY) ? -1 : 0;
    const int previous_x = cell.x-x_step, previous_y = cell.y-y_step;
    if (previous_x < 0 || previous_x >= 128 || previous_y < 0 || previous_y >= 128) return;
    const auto previous_ceiling = level.attribute(previous_x,previous_y,2);
    if (!(level.attribute(cell.x,cell.y,6) & 1)) {
        if (previous_ceiling) boundary = depth;
        return;
    }
    if (previous_ceiling) return;
    // At a two-axis crossing the DOS record uses the Y side and the diagonal neighbour.
    const int side = y_step ? (y_step > 0 ? 6 : 2) : (x_step > 0 ? 0 : 4);
    int u = fraction >> 10;
    // Quadrant 2's corner handler complements AX but stores the original DI.
    if ((side == 0 || side == 2) && !(x_step < 0 && y_step < 0)) u = 63-u;
    column.hits.at(column.count++) = {cell.y*128+cell.x,side,u,depth,boundary,
                                     level.attribute(previous_x,previous_y,0)};
}

std::optional<first_person::VerticalSpan> secondary_span(int scale, int boundary,
                                                         unsigned offset,int factor) {
    if (scale < 2*factor || scale/factor > 82) return {};
    const int height = scale-factor;
    const int divisor = height < 32*factor ? height+factor : height;
    const int bias = height < 32*factor ? 0 : 1;
    const int origin = 82*factor-1-height;
    // The generator emits only offsets below 16, reading 15-offset.
    const int phase = 16*divisor-1-32+bias;
    if (phase < 0) return {};
    // N_NORM:0020 and N_SETUP:82DB. The latter rounds 5B0000h/(row+1).
    const int denominator = 1 + std::min(81,3*(scale/factor)/2);
    const int threshold = (0x5b0000 + denominator/2)/denominator;
    const int clip = boundary > 0 && boundary >= threshold
        ? std::max(0,82*factor-factor*0x5b0000/boundary) : 0;
    const int begin = std::max(origin-phase/32,clip-1);
    if (begin > origin) return {};
    return first_person::VerticalSpan{begin,origin+1,origin,phase,32,divisor,offset};
}

unsigned secondary_texel_offset(const Level& level,const SecondaryHit& h) {
    const unsigned material = level.secondary_material(level.attribute(h.cell%128,h.cell/128,8), h.side);
    return material*1024+h.column*16;
}

std::optional<SecondarySurface> resolve_secondary(const Level& level,const TextureSlots& textures,
    const ShadeTables* shades,const SecondaryHit& hit,const WallHit& primary,Viewport view) {
    if (hit.depth<=0) return {};
    const int scale=hit.depth==primary.depth ? primary.scale : view.scale*0x5b0000/hit.depth;
    auto span=secondary_span(scale,hit.boundary,0,view.scale);
    if (!span) return {};
    const unsigned offset=secondary_texel_offset(level,hit);
    span->offset=offset%4096;
    const auto table=shades ? shades->wall_table(hit.shade_attribute,scale/view.scale) : std::nullopt;
    return SecondarySurface{*span,offset/4096,require_texture(textures,offset/4096),table};
}

void compose_secondary(const Level& level, const TextureSlots& textures, const std::array<std::uint32_t,256>& colors,
                       const std::vector<SecondaryColumn>& columns,
                       first_person::RenderWorkers& workers, WallFrame& frame, const ShadeTables* shades,
                       vortex::first_person::SpanBatch& batch,std::vector<std::uint32_t>& samples) {
    std::size_t count = 0;
    for (const auto& col : columns) count += col.count;
    const Viewport view(int(columns.size())/scene_width);
    batch.reset();
    samples.clear();
    batch.spans.reserve(count);
    samples.reserve(16*count);
    for (int x=0;x<view.width();++x) {
        for (unsigned i=0;i<columns[x].count;++i) {
            const auto surface=resolve_secondary(level,textures,shades,columns[x].hits[i],frame.hits[x],view);
            if (!surface) continue;
            auto span=surface->span;
            const IndexedMaterial material{surface->texture.indices.data()+span.offset,16,1,colors.data(),
                                           surface->shade ? shades->translation(*surface->shade) : nullptr};
            span.offset=unsigned(samples.size());
            const auto first=samples.size();
            samples.resize(first+16);
            material.write(samples.data()+first,16);
            batch.spans.push_back(span);
        }
        batch.endColumn();
    }
    if (!workers.composeVerticalSpans(frame.pixels,view.width(),view.height(),batch.columns.data(),
                                      batch.spans.data(),batch.spans.size(),samples.data(),samples.size()))
        throw std::logic_error("Invalid secondary face batch");
}
}
