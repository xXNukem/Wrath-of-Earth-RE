#pragma once

#include "game/camera.h"
#include "resources/shade_tables.h"
#include <vortex/render/first_person/sprites/sprite_types.h>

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
};

struct SpriteColumn {
    int screen_x, source_x;
};

struct PreparedSprite {
    std::size_t image;
    std::uint32_t depth;
    int half_size, first_row, past_row;
    unsigned shade_table;
    bool alternate;
    std::vector<SpriteColumn> columns;

    // Empty means preserve the destination. Coordinates are logical viewport pixels.
    std::optional<std::uint8_t> output_index(const ShadeTables& shades, std::uint8_t source,
                                             int x, int y, bool unshaded = false) const;
};

std::vector<PreparedSprite> prepare_sprites(const vortex::sprites::Bank& bank,
    const std::vector<WorldSprite>& sprites, const CameraPose& pose, const ColumnRay& forward,
    const std::array<std::uint32_t, scene_width>& primary_depth, const ShadeTables& shades);
}
