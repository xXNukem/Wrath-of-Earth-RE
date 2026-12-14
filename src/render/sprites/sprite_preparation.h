#pragma once

#include "geometry/camera.h"
#include <vortex/render/first_person/sprites/indexed_actors.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
// Input coordinates are raw 16.16. For a directional selector, group includes
// any caller-selected group increment. Otherwise it is the direct byte offset.
struct WorldSprite {
    std::int32_t x, y;
    std::uint16_t base;
    std::uint8_t group;
    std::optional<std::uint8_t> light; // Empty samples the current world cell.
    std::optional<std::uint8_t> orientation;
    bool alternate = false;
    std::optional<unsigned> live_table; // Resolved runtime selector for nonstatic light.
    std::optional<bool> friendlyContact{}; // A240h permits type 4 with flags bit 0 clear.
    std::optional<unsigned> cellIndex{}; // Source record tested by expression 1Ah.
    std::optional<unsigned> entityIndex{};
};

using SpriteScratch = vortex::sprites::IndexedActorLayer;

vortex::sprites::IndexedProjection sprite_projection(const CameraPose&, const ColumnRay&, const Viewport&);
// The actor reader borrows the level's visible records and bank for one call.
vortex::sprites::IndexedActorBatch actor_batch(const vortex::sprites::Bank&,
    const std::vector<WorldSprite>&,const CameraPose&);
}
