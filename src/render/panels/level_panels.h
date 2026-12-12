#pragma once
#include "render/level_assets.h"
#include "render/hud_state.h"
#include "render/sprites/sprite_raster.h"
#include "render/visited_cells.h"
#include <vortex/render/first_person/sprites/indexed_panels.h>

namespace woe {
class LevelPanels {
  public:
    std::optional<std::size_t> useTarget;
    std::vector<std::size_t> centeredPanels, centeredCells;
    std::optional<HudContact> contact;
    std::vector<SightCandidate> candidates;
    const SpriteColumns &prepare(const LevelAssets &, const VisitedCells &, const SpriteBatch &, CameraPose,
                                 ColumnRay, Viewport, Shading, const std::vector<WallHit> &, SpriteScratch &);

  private:
    vortex::sprites::IndexedPanels composition_;
};
} // namespace woe
