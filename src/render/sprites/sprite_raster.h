#pragma once

#include "render/frame.h"
#include "render/sprites/sprite_preparation.h"
#include "resources/shade_tables.h"
#include <vortex/render/first_person/vertical_spans.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vortex::first_person { class RenderWorkers; }

namespace woe {
struct SpriteBatch {
    const vortex::sprites::Bank& bank;
    const std::vector<WorldSprite>& objects;
    std::size_t cell_count{}; // Placements before panels, including floor objects and flights.
};

using SpriteColumns = vortex::sprites::IndexedSpriteColumns;
void draw_sprites(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                  const ShadeTables& shades, const std::array<std::uint32_t, 256>& colors,
                  vortex::first_person::RenderWorkers& workers, const Viewport& view,
                  Shading shading, WallFrame& frame, vortex::first_person::SpanBatch* scratch=nullptr,
                  SpriteScratch* sprite_scratch=nullptr);
}
