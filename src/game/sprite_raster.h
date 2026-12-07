#pragma once

#include "game/primary_walls.h"
#include <vortex/render/first_person/walls/vertical_spans.h>
#include "game/sprite_preparation.h"

namespace vortex::first_person { class RenderWorkers; }

namespace woe {
struct SpriteBatch {
    const vortex::sprites::Bank& bank;
    const std::vector<WorldSprite>& objects;
};

using SpriteColumns = std::vector<std::vector<vortex::first_person::VerticalSpan>>;
SpriteColumns sprite_spans(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                           const ShadeTables& shades, Viewport view, Shading shading,
                           const std::vector<WallHit>& hits);

void draw_sprites(const SpriteBatch& batch, const CameraPose& pose, const ColumnRay& forward,
                  const ShadeTables& shades, const std::array<std::uint32_t, 256>& colors,
                  vortex::first_person::RenderWorkers& workers, Viewport view,
                  Shading shading, WallFrame& frame);
}
