#include "game/secondary_faces.h"
#include "resources/level.h"
#include "resources/normal_palette.h"
#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/render_workers.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace woe {
using namespace vortex;
void secondary_crossing(const Level& level, const GridRay& ray, const RayCellInterval& cell,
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
    const double along = y_step ? ray.origin.x + cell.enter*ray.direction.x
                                : ray.origin.y + cell.enter*ray.direction.y;
    int u = x_step && y_step ? 0 : int((along-std::floor(along))*64);
    // Quadrant 2's corner handler complements AX but stores the original DI.
    if ((side == 0 || side == 2) && !(x_step < 0 && y_step < 0)) u = 63-u;
    column.hits.at(column.count++) = {cell.y*128+cell.x,side,u,depth,boundary};
}

std::optional<first_person::VerticalSpan> secondary_span(int scale, int boundary,
                                                         unsigned offset) {
    if (scale < 2 || scale > 82) return {};
    const int height = scale-1;
    const int divisor = height < 32 ? height+1 : height;
    const int bias = height < 32 ? 0 : 1;
    const int origin = 81-height;
    // The generator emits only offsets below 16, reading 15-offset.
    const int phase = 16*divisor-1-32+bias;
    if (phase < 0) return {};
    // N_NORM:0020 and N_SETUP:82DB. The latter rounds 5B0000h/(row+1).
    const int denominator = 1 + std::min(81,3*scale/2);
    const int threshold = (0x5b0000 + denominator/2)/denominator;
    const int clip = boundary > 0 && boundary >= threshold
        ? std::max(0,82-0x5b0000/boundary) : 0;
    const int begin = std::max(origin-phase/32,clip-1);
    if (begin > origin) return {};
    return first_person::VerticalSpan{begin,origin+1,origin,phase,32,divisor,offset};
}

void compose_secondary(const Level& level, const TextureSlots& textures, const NormalPalette& palette,
                       const std::vector<SecondaryColumn>& columns,
                       first_person::RenderWorkers& workers, WallFrame& frame) {
    std::size_t count = 0;
    for (const auto& col : columns) count += col.count;
    std::array<first_person::ColumnSpans,scene_width> ranges{};
    std::vector<first_person::VerticalSpan> spans;
    std::vector<std::uint32_t> samples;
    spans.reserve(count);
    samples.reserve(16*count);
    const auto& data = level.decoded();
    for (int x=0;x<scene_width;++x) {
        auto& range = ranges[x];
        range.first = unsigned(spans.size());
        for (unsigned i=0;i<columns[x].count;++i) {
            const auto& h = columns[x].hits[i];
            if (h.depth <= 0) continue;
            const auto& primary = frame.hits[x];
            const int scale = h.depth == primary.depth ? primary.scale : 0x5b0000/h.depth;
            const auto span = secondary_span(scale,h.boundary,unsigned(samples.size()));
            if (!span) continue;
            const int a8 = level.attribute(h.cell%128,h.cell/128,8);
            const int word = 0x29000 + 8*a8 + h.side;
            const unsigned material = data.at(word) | data.at(word+1)<<8;
            const auto& texture = textures.at(material/4);
            if (!texture) throw std::runtime_error("Missing secondary texture");
            const int base = (material%4)*1024+h.column*16;
            for (int v=0;v<16;++v) {
                const auto rgb = palette.rgb8(texture->indices[base+v]);
                samples.push_back(packOpaqueRgb(rgb[0],rgb[1],rgb[2]));
            }
            spans.push_back(*span);
            ++range.count;
        }
    }
    if (!workers.composeVerticalSpans(frame.pixels,scene_width,scene_height,ranges.data(),
                                      spans.data(),spans.size(),samples.data(),samples.size()))
        throw std::logic_error("Invalid secondary face batch");
}
}
