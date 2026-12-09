#pragma once

#include "geometry/camera.h"
#include "resources/shade_tables.h"
#include <vortex/render/first_person/sprites/indexed_billboards.h>

namespace woe {
// Input coordinates are raw 16.16. For a directional selector, group includes
// any caller-selected group increment. Otherwise it is the direct byte offset.
struct WorldSprite {
    std::int32_t x, y;
    std::uint16_t base;
    std::uint8_t group, light;
    std::optional<std::uint8_t> orientation;
    bool alternate = false;
    std::optional<unsigned> live_table; // Resolved runtime selector for nonstatic light.
    std::optional<bool> friendlyContact{}; // A240h permits type 4 with flags bit 0 clear.
    std::optional<unsigned> cellIndex{}; // Source record tested by expression 1Ah.
    std::optional<unsigned> entityIndex{};
};

using PreparedSprite = vortex::sprites::IndexedBillboard;

struct SpriteScratch {
    std::vector<std::uint32_t> wall_depth;
    std::vector<vortex::sprites::IndexedPlacement> placements;
    std::vector<PreparedSprite> sprites;
    vortex::sprites::IndexedSpriteSpans spans;
};

vortex::sprites::IndexedProjection sprite_projection(const CameraPose&, const ColumnRay&, Viewport);
void prepare_sprites(const vortex::sprites::Bank& bank,
    const std::vector<WorldSprite>& sprites, const CameraPose& pose, const ColumnRay& forward,
    const std::vector<std::uint32_t>& primary_depth, const ShadeTables& shades, Viewport view,
    bool unshaded, SpriteScratch& scratch,bool retainEmpty=false);
}
