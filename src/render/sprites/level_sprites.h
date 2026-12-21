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
    const auto& bank() const { return bank_; }
    SpriteBatch visible(const VisitedCells&, const Level&, const ItemCatalog&, std::uint64_t ticks, bool infrared);

private:
    vortex::sprites::Bank bank_;
    unsigned commonBase_;
    std::vector<WorldSprite> visible_;
};
}
