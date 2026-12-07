#include "game/sprite_raster.h"
#include <vortex/render/first_person/render_workers.h>
#include <algorithm>
#include <stdexcept>

namespace woe {
SpriteColumns sprite_spans(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                           const ShadeTables& shades, Viewport view, Shading shading,
                           const std::vector<WallHit>& hits) {
    using namespace vortex::first_person;
    std::array<std::uint32_t, scene_width> primary{};
    auto depth = [&](int x) {
        const auto& hit = hits.at(x);
        return hit.kind ? std::uint32_t(hit.depth) : UINT32_MAX;
    };
    // Retain a logical column if at least one of its physical rays admits it.
    for (int x = 0; x < view.width(); ++x)
        primary[x / view.scale] = std::max(primary[x / view.scale], depth(x));
    const auto sprites = prepare_sprites(batch.bank, batch.objects, pose, forward, primary, shades);
    if (sprites.empty()) return {};
    SpriteColumns columns(view.width());
    for (const auto& sprite : sprites) {
        const auto& indices = batch.bank.images[sprite.image].indices;
        for (const auto& column : sprite.columns) {
            for (int x = column.screen_x * view.scale; x < (column.screen_x + 1) * view.scale; ++x) {
                if (sprite.depth >= depth(x)) continue;
                auto& spans = columns[x];
                for (int y = sprite.first_row; y < sprite.past_row; ++y) {
                    constexpr int horizon = scene_height / 2;
                    const bool upper = y < horizon;
                    const int outward = upper ? horizon - 1 - y : y - horizon;
                    const int offset = wall_row_offset(sprite.half_size + 1, outward);
                    const int v = upper ? 31 - offset : 32 + offset;
                    const auto index = sprite.output_index(shades, indices[v * 64 + column.source_x],
                                            column.screen_x, y, shading == Shading::unshaded);
                    if (!index) continue;
                    const int begin = y * view.scale, end = begin + view.scale;
                    if (!spans.empty() && spans.back().offset == *index && spans.back().end == begin)
                        spans.back().end = end;
                    else
                        spans.push_back({begin, end, 0, 0, 0, 1, *index});
                }
            }
        }
    }
    return columns;
}

void draw_sprites(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                  const ShadeTables& shades, const std::array<std::uint32_t, 256>& colors,
                  vortex::first_person::RenderWorkers& workers, Viewport view,
                  Shading shading, WallFrame& frame) {
    using namespace vortex::first_person;
    const auto columns = sprite_spans(batch, pose, forward, shades, view, shading, frame.hits);
    if (columns.empty()) return;
    std::vector<ColumnSpans> ranges;
    std::vector<VerticalSpan> ordered;
    for (const auto& column : columns) {
        ranges.push_back({static_cast<unsigned>(ordered.size()), static_cast<unsigned>(column.size())});
        ordered.insert(ordered.end(), column.begin(), column.end());
    }
    if (!workers.composeVerticalSpans(frame.pixels, view.width(), view.height(), ranges.data(),
                                      ordered.data(), ordered.size(), colors.data(), colors.size()))
        throw std::logic_error("Invalid sprite span batch");
}
}
