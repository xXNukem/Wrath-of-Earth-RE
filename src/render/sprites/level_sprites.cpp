#include "render/sprites/level_sprites.h"
#include "world/level.h"

#include <stdexcept>

namespace woe {
LevelSprites::LevelSprites(const Level& level) {
    for (const auto& pixels : level.sprites()) {
        auto& image = bank_.images.emplace_back();
        image.texture.width = image.texture.height = 64;
        image.indices.assign(pixels.begin(), pixels.end());
    }
    const auto& instances = level.instances();
    for (const auto& cell : instances.cells) {
        const auto x = cell.x() >> 16, y = cell.y() >> 16;
        if (x >= 128 || y >= 128) continue;
        const auto light = level.attribute(x, y, 0);
        cells_.push_back({cell.x(), cell.y(), cell.base(), cell.group(), light, {}, false, {}});
    }
    for (const auto& entity : instances.entities) {
        if ((entity.flags() & 2) && (entity.dispatch() & 7) < 3) continue;
        // Level 000 stores only dispatch entries 0 and 8 (IM-016B).
        if (entity.dispatch() != 0 || entity.direction_selector() > 1)
            throw std::runtime_error("Unknown stored level-000 sprite selector");
        const auto light = level.attribute(entity.cell_x(), entity.cell_y(), 0);
        const auto facing = entity.direction_selector() ? std::optional(entity.orientation()) : std::nullopt;
        entities_.push_back({entity.x(), entity.y(), entity.base(), entity.group(), light,
                             facing, entity.effect() >= 0x80 && entity.effect() != 0xff, {},
                             (entity.flags() & 1) ? std::nullopt : std::optional<bool>(entity.flags() >= 0x80)});
    }
    visible_.reserve(cells_.size() + entities_.size());
}

SpriteBatch LevelSprites::visible(const VisitedCells& visited) {
    const auto seen = [&](int x, int y) {
        return x >= 0 && x < 128 && y >= 0 && y < 128 &&
               visited[y * 128 + x].load(std::memory_order_relaxed);
    };
    visible_.clear();
    // N_NORM 0CA8 and 2895–28EA. Type 1 precedes type 4 on depth ties.
    for (const auto& cell : cells_)
        if (seen(cell.x >> 16, cell.y >> 16)) visible_.push_back(cell);
    const auto cell_count=visible_.size();
    for (const auto& entity : entities_) {
        const int x = entity.x >> 16, y = entity.y >> 16;
        bool found = false;
        for (int dy = -1; dy <= 1 && !found; ++dy)
            found = seen(x-1,y+dy) || seen(x,y+dy) || seen(x+1,y+dy);
        if (found) visible_.push_back(entity);
    }
    return {bank_, visible_, cell_count};
}
}
