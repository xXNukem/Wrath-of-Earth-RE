#pragma once

#include "game/primary_walls.h"
#include "game/horizontal_planes.h"
#include <vortex/render/first_person/walls/vertical_spans.h>

namespace woe {
struct SecondaryHit {
    int cell, side, column, depth, boundary;
};

// A straight ray crosses at most 127 X and 127 Y boundaries inside this map.
struct SecondaryColumn {
    std::array<SecondaryHit,254> hits;
    unsigned count = 0;
};

void secondary_crossing(const Level& level, const vortex::GridRay& ray,
                        const vortex::RayCellInterval& cell, int depth,
                        int& boundary, SecondaryColumn& column);

std::optional<vortex::first_person::VerticalSpan> secondary_span(
    int scale, int boundary, unsigned atlas_offset);

void compose_secondary(const Level& level, const TextureSlots& textures, const NormalPalette& palette,
                       const std::vector<SecondaryColumn>& columns,
                       vortex::first_person::RenderWorkers& workers, WallFrame& frame);
}
