#pragma once

#include "render/visited_cells.h"
#include "resources/sprites.h"
#include "render/sprites/sprite_raster.h"

#include <cstdint>
#include <vector>

namespace woe {
struct ItemCatalog;
class LevelSprites {
public:
    LevelSprites(const Level& level, const std::vector<Sprite>& common);
    SpriteBatch visible(const VisitedCells& visited, const Level& level, const ItemCatalog& items, std::uint64_t ticks);

private:
    vortex::sprites::Bank bank_;
    unsigned commonBase_;
    std::vector<WorldSprite> visible_;
};
}
