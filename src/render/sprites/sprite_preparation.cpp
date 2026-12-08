#include "render/sprites/sprite_preparation.h"

namespace woe {
vortex::sprites::IndexedProjection sprite_projection(const CameraPose& pose, const ColumnRay& forward,
                                                     Viewport view) {
    return {pose.x, pose.y, forward.dx, forward.dy, scene_width, scene_height, view.scale,
            176, 0x5b0000, 0x54b6};
}

void prepare_sprites(const vortex::sprites::Bank& bank,
    const std::vector<WorldSprite>& sprites, const CameraPose& pose, const ColumnRay& forward,
    const std::vector<std::uint32_t>& primary_depth, const ShadeTables& shades, Viewport view,
    bool unshaded, SpriteScratch& scratch,bool retainEmpty) {
    auto& placements = scratch.placements;
    placements.clear();
    placements.reserve(sprites.size());
    for (const auto& sprite : sprites) {
        unsigned offset = sprite.group;
        if (sprite.orientation) {
            const unsigned sector = ((unsigned(pose.heading) + 256) / 512 - *sprite.orientation) & 7;
            offset = (8 * offset + sector) & 255;
        }
        placements.push_back({sprite.x, sprite.y, sprite.base + offset});
    }
    const auto resolve_style = [&](std::size_t instance, int half_size) {
        const auto& sprite = sprites[instance];
        auto table = shades.wall_table(sprite.light, half_size);
        if (!table) table = sprite.live_table;
        vortex::sprites::IndexedSpriteStyle style;
        if (table) {
            const auto* translation = shades.translation(*table);
            if (!unshaded) style.translation = translation;
        }
        if (sprite.alternate) style.oddCellColor = 255;
        return style;
    };
    vortex::sprites::prepareIndexedBillboards(sprite_projection(pose, forward, view), bank,
                                             placements, primary_depth, resolve_style, scratch.sprites,retainEmpty);
}
}
