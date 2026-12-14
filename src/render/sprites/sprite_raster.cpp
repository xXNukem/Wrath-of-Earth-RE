#include "render/sprites/sprite_raster.h"
#include <vortex/render/first_person/render_workers.h>

#include <array>
#include <cstdint>
#include <stdexcept>

namespace woe {
void draw_sprites(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                  const ShadeTables& shades, const std::array<std::uint32_t, 256>& colors,
                  vortex::first_person::RenderWorkers& workers, const Viewport& view,
                  Shading shading, WallFrame& frame, vortex::first_person::SpanBatch* scratch,
                  SpriteScratch* sprite_scratch) {
    using namespace vortex::first_person;
    SpriteScratch local_sprites;
    const auto lights = shading == Shading::unshaded ? vortex::IndexedLighting{}
                                                    : shades.lighting(shading == Shading::infrared)
                                                        .withDepthScale(scene_focal_pixels,view.focal);
    auto& layer=sprite_scratch ? *sprite_scratch : local_sprites;
    const auto& columns=layer.prepare({sprite_projection(pose,forward,view),frame.hits,lights},
                                      actor_batch(batch.bank,batch.objects,pose));
    if (columns.empty()) return;
    SpanBatch local;
    auto& stored = scratch ? *scratch : local;
    if (!vortex::sprites::composeIndexedSpriteColumns(columns, colors, workers, stored, view.width(),
                                                      view.height(), frame.pixels))
        throw std::logic_error("Invalid sprite span batch");
}
}
