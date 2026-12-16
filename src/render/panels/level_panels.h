#pragma once
#include "render/level_assets.h"
#include "render/hud_state.h"
#include "render/sprites/sprite_raster.h"
#include "render/visited_cells.h"
#include "world/projectiles.h"
#include <vortex/render/first_person/sprites/indexed_panels.h>

#include <cstddef>
#include <optional>
#include <vector>

namespace woe {
// Native initial or current travel frame. Stippled panels have a color instead of a slot.
std::optional<unsigned> panel_slot(const LevelAssets&, std::size_t index);

class LevelPanels {
  public:
    std::optional<std::size_t> useTarget;
    std::vector<std::size_t> centeredPanels, centeredCells;
    // The DOS list also retains projected anchors behind primary walls.
    std::vector<std::size_t> visiblePanels;
    std::optional<std::size_t> visibleDoor;
    std::optional<unsigned> speaker;
    std::optional<HudContact> contact;
    std::vector<SightCandidate> candidates;
    const SpriteColumns &prepare(const LevelAssets &,const VisitedCells &,const SpriteBatch &,CameraPose,
                                 const vortex::sprites::GridObjectView &,SpriteScratch &);
};
} // namespace woe
