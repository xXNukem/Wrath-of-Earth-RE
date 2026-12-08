#include "render/sprites/sprite_raster.h"
#include <vortex/render/first_person/render_workers.h>
#include <stdexcept>

namespace woe {
const SpriteColumns& sprite_spans(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                           const ShadeTables& shades, Viewport view, Shading shading,
                           const std::vector<WallHit>& hits, SpriteScratch& scratch) {
    auto& primary = scratch.wall_depth;
    primary.resize(view.width());
    for (int x = 0; x < view.width(); ++x) {
        const auto& hit = hits.at(x);
        primary[x] = hit.kind ? std::uint32_t(hit.depth) : UINT32_MAX;
    }
    prepare_sprites(batch.bank, batch.objects, pose, forward, primary, shades, view,
                    shading == Shading::unshaded, scratch);
    vortex::sprites::prepareIndexedSpriteSpans(sprite_projection(pose, forward, view), batch.bank,
                                               scratch.sprites, scratch.spans);
    return scratch.spans.columns;
}

void draw_sprites(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                  const ShadeTables& shades, const std::array<std::uint32_t, 256>& colors,
                  vortex::first_person::RenderWorkers& workers, Viewport view,
                  Shading shading, WallFrame& frame, vortex::first_person::SpanBatch* scratch,
                  SpriteScratch* sprite_scratch) {
    using namespace vortex::first_person;
    SpriteScratch local_sprites;
    const auto& columns = sprite_spans(batch, pose, forward, shades, view, shading, frame.hits,
                                       sprite_scratch ? *sprite_scratch : local_sprites);
    if (columns.empty()) return;
    SpanBatch local;
    auto& stored = scratch ? *scratch : local;
    if (!vortex::sprites::composeIndexedSpriteColumns(columns, colors, workers, stored, view.width(),
                                                      view.height(), frame.pixels))
        throw std::logic_error("Invalid sprite span batch");
}
}
