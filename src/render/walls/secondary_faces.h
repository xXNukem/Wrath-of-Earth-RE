#pragma once

#include "render/frame.h"
#include "resources/texture_library.h"
#include "geometry/viewport.h"
#include <vortex/render/first_person/raycast/grid_traversal.h>
#include <vortex/render/first_person/walls/vertical_spans.h>

namespace vortex::first_person { class RenderWorkers; }
namespace woe {
class Level;
class ShadeTables;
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

struct SecondarySurface {
    vortex::first_person::VerticalSpan span;
    unsigned slot;
    const IndexedTexture& texture;
    std::optional<unsigned> shade;
};
std::optional<SecondarySurface> resolve_secondary(const Level&,const TextureSlots&,const ShadeTables*,
    const SecondaryHit&,const WallHit&,Viewport);

void compose_secondary(const Level& level, const TextureSlots& textures, const std::array<std::uint32_t,256>& colors,
                       const std::vector<SecondaryColumn>& columns,
                       vortex::first_person::RenderWorkers& workers, WallFrame& frame, const ShadeTables* shades,
                       vortex::first_person::SpanBatch& batch,std::vector<std::uint32_t>& samples);
}
