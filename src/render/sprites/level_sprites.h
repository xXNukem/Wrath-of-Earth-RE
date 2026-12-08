#pragma once

#include "render/visited_cells.h"
#include "render/sprites/sprite_raster.h"

namespace woe {
class LevelSprites {
public:
    explicit LevelSprites(const Level& level);
    SpriteBatch visible(const VisitedCells& visited);

private:
    vortex::sprites::Bank bank_;
    std::vector<WorldSprite> cells_, entities_, visible_;
};
}
