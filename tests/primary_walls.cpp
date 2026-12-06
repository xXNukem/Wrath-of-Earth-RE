#include "game/primary_walls.h"
#include "resources/level.h"
#include "resources/rsc_archive.h"
#include "resources/normal_palette.h"
#include "resources/texture_library.h"
#include <vortex/core/graphics/color.h>
#include <iostream>
#include <tuple>

namespace {
auto fields(const woe::WallHit& h) {
    return std::tie(h.x,h.y,h.kind,h.slot,h.column,h.depth,h.scale,h.face);
}
}

int main(int argc, char** argv) {
    using namespace vortex;
    using woe::primary_contact;
    const RayCellInterval cell{1,0,1,2,gridMinX,gridMaxX};
    const GridRay ray{{0,.5},{1,0}};
    if (primary_contact(0,ray,cell)) return 1;
    for (int kind : {1,3}) {
        const auto h = primary_contact(kind,ray,cell);
        if (!h || h->face != gridMinX || h->distance != 1 || h->u != .5) return 2;
    }
    const auto inset = primary_contact(2,ray,cell);
    if (!inset || inset->distance != 1.25 || inset->u != .5) return 3;
    if (primary_contact(2,{{0,.75},{1,0}},cell)) return 4;
    const auto edge = primary_contact(2,{{0,.25},{1,0}},cell);
    if (!edge || edge->u != 0) return 5;
    // Enter at X, miss the near X face, then reach the inset's near Y face.
    const auto side = primary_contact(2,{{0,-.5},{1,.5}},cell);
    if (!side || side->face != gridMinY || side->distance != 1.5 || side->u != .5) return 6;
    const auto corner = primary_contact(2,{{0,0},{1,1}},{1,1,1,2,gridMinX|gridMinY,0});
    if (!corner || corner->face != gridMinY || corner->distance != 1.25 || corner->u != 0) return 14;
    // Check the 6501h accumulator across the 32-row transition and viewport clipping.
    for (int height = 32; height < 280; ++height) {
        int accumulator = 0;
        int source = 0;
        for (int row = 0; row < height && row < 82; ++row) {
            accumulator += 32;
            if (accumulator > height) {
                accumulator -= height;
                ++source;
            }
            if (woe::wall_row_offset(height,row) != source) return 15;
        }
    }
    if (argc == 1) return 0;
    const auto serial = woe::render_level_zero(argv[1],1);
    const auto parallel = woe::render_level_zero(argv[1],4);
    if (serial.pixels != parallel.pixels || serial.ceiling_zero != parallel.ceiling_zero) return 7;
    for (int i = 0; i < 256; ++i) {
        const auto& h = serial.hits[i];
        if (!h.kind || fields(h) != fields(parallel.hits[i])) return 8;
        if (argc == 3)
            std::cout << i << ' ' << h.x << ' ' << h.y << ' ' << h.kind << ' ' << h.face
                      << ' ' << h.slot << ' ' << h.column << ' ' << h.depth << ' ' << h.scale << '\n';
    }
    // Check a selector that changes with both route and face, from the level bytes.
    woe::RscArchive archive(std::filesystem::path(argv[1]) / "WOE.RSC");
    woe::TextureLibrary library(std::filesystem::path(argv[1]) / "WOE.LIB");
    const auto level = woe::Level::load(archive, 0, library.size());
    const auto palette = woe::NormalPalette::load(archive, std::filesystem::path(argv[1]) / "WOE.EXE");
    const unsigned faces[] = {gridMinX, gridMaxY, gridMaxX, gridMinY};
    for (int kind : {1,2,3}) {
        for (int side = 0; side < 4; ++side) {
            const int address = (kind == 1 ? 0x28060 : 0x28818) + 2 * side;
            const auto& data = level.decoded();
            const int expected = data.at(address) + 256 * data.at(address + 1);
            if (woe::primary_wall_slot(level,kind,3,faces[side]) != expected) return 9;
        }
    }
    // Static DOS crossing checks. Depth differences are intentional and measured
    // for the original table versus IM-005 directions, in raw 16.16 units.
    struct Reference { int column, x, y, face, dosDepth, difference; };
    for (auto r : {Reference{0,50,127,gridMinY,942751,-319},
                   Reference{128,54,114,gridMinX,1476299,-863},
                   Reference{137,58,110,gridMinX,1826023,-1046},
                   Reference{255,38,114,gridMaxY,518576,259}}) {
        const auto& h = serial.hits[r.column];
        if (h.x != r.x || h.y != r.y || h.face != unsigned(r.face) ||
            h.depth - r.dosDepth != r.difference || h.scale != 0x5b0000 / h.depth) return 10;
        // Run the small-size row generator at WOE.EXE 1042:64C9 independently.
        const auto texture = library.read(level,h.slot);
        if (!texture) return 11;
        const int limit = h.scale + 2;
        int accumulator = limit - 32;
        int rows = 0;
        for (int source = 1; rows < limit-1; ++source) {
            accumulator += limit;
            if (accumulator <= 0) continue;
            accumulator -= 32;
            for (int half : {-1,1}) {
                const int y = half < 0 ? 81-rows : 82+rows;
                const int v = half < 0 ? 31-source : 32+source;
                const auto rgb = palette.rgb8(texture->wall(h.column,v));
                if (serial.pixels[y*256+r.column] != vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2])) return 12;
            }
            ++rows;
        }
        for (int row = 0; row < rows; ++row)
            if (serial.ceiling_zero[(81-row)*256+r.column]) return 13;
    }
    // Independent level-000 vectors from the row distance table, signed basis,
    // map bytes and LIB offsets. Check each pixel in the original VGA pair.
    struct PlaneSample { int row, x, floorSlot, ceilingSlot, offset; };
    for (auto sample : {PlaneSample{81,0,7,0,3190}, PlaneSample{81,254,7,0,1291},
                        PlaneSample{9,234,227,23,3040}, PlaneSample{8,234,12,22,3147}}) {
        const auto floor = library.read(level,sample.floorSlot).value().indices[sample.offset];
        const auto ceiling = library.read(level,sample.ceilingSlot).value().indices[sample.offset];
        auto color = [&](int index) {
            const auto rgb = palette.rgb8(index);
            return vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2]);
        };
        for (int x = sample.x; x < sample.x + 2; ++x) {
            const int top = (81-sample.row)*256+x;
            // Both transparent vectors address the first (zero-filled) pre-roll row.
            // IM-010 overlays the r=9 pair with secondary material index 38.
            const int composite = sample.row == 9 ? 38 : ceiling;
            if (serial.pixels[top] != color(composite) ||
                serial.ceiling_zero[top] != (ceiling == 0) ||
                serial.pixels[(82+sample.row)*256+x] != color(floor)) return 16;
        }
    }
}
