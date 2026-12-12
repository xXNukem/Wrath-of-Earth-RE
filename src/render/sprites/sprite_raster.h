#pragma once

#include "render/frame.h"
#include <vortex/render/first_person/vertical_spans.h>
#include "render/sprites/sprite_preparation.h"

namespace vortex::first_person { class RenderWorkers; }

namespace woe {
struct SpriteBatch {
    const vortex::sprites::Bank& bank;
    const std::vector<WorldSprite>& objects;
    std::size_t cell_count{}; // Leading type-1 placements in a level batch.
};

using SpriteColumns = vortex::sprites::IndexedSpriteColumns;
const std::vector<std::uint32_t>& primary_depths(const std::vector<WallHit>& hits,SpriteScratch& scratch);
const SpriteColumns& sprite_spans(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                           const ShadeTables& shades, Viewport view, Shading shading,
                           const std::vector<WallHit>& hits, SpriteScratch& scratch);

void draw_sprites(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                  const ShadeTables& shades, const std::array<std::uint32_t, 256>& colors,
                  vortex::first_person::RenderWorkers& workers, Viewport view,
                  Shading shading, WallFrame& frame, vortex::first_person::SpanBatch* scratch=nullptr,
                  SpriteScratch* sprite_scratch=nullptr);
}
