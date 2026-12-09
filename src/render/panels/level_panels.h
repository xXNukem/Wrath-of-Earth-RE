#pragma once
#include "render/level_assets.h"
#include "render/hud_state.h"
#include "render/sprites/sprite_raster.h"
#include "render/visited_cells.h"
#include <vortex/render/first_person/raycast/projected_segment.h>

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
    struct Node {
        bool panel;
        std::size_t index;
        std::int64_t depth;
        int height;
    };
    struct Panel {
        std::size_t index;
        vortex::sprites::IndexedSplit64 split;
        vortex::first_person::ProjectedSegment segment;
    };
    std::vector<Node> order_;
    std::vector<Panel> panels_;
    std::vector<std::size_t> entities_;
};
} // namespace woe
