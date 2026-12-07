#pragma once

#include "game/primary_walls.h"
#include "game/horizontal_planes.h"
#include <vortex/render/first_person/walls/vertical_spans.h>

namespace woe {
struct SecondaryHit {
    int cell, side, column, depth, boundary;
    std::uint8_t shade_attribute;
};

// A straight ray crosses at most 127 X and 127 Y boundaries inside this map.
struct SecondaryColumn {
    std::array<SecondaryHit,254> hits;
    unsigned count = 0;
};

void secondary_crossing(const Level& level, const vortex::RayCellInterval& cell, std::uint16_t fraction, int depth,
                        int& boundary, SecondaryColumn& column);

std::optional<vortex::first_person::VerticalSpan> secondary_span(
    int scale, int boundary, unsigned atlas_offset,int factor=1);

unsigned secondary_texel_offset(const Level&,const SecondaryHit&);

void compose_secondary(const Level& level, const TextureSlots& textures, const NormalPalette& palette,
                       const std::vector<SecondaryColumn>& columns,
                       vortex::first_person::RenderWorkers& workers, WallFrame& frame, const ShadeTables* shades = nullptr);
}
