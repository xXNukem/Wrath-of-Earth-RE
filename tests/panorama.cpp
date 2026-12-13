#include "reference_digest.h"
#include "render/planes/horizontal_planes.h"
#include "render/frame.h"
#include "world/level.h"
#include "resources/normal_palette.h"
#include "resources/panorama.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/render_workers.h>

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <utility>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    using namespace woe;
    const std::filesystem::path dir = argv[1];
    RscArchive archive(dir / "WOE.RSC");
    TextureLibrary library(dir / "WOE.LIB");
    const auto level = Level::load(archive, 0, library.size());
    const auto sky = Panorama::load(level.panorama_stream(), archive);

    for (const auto& point : {std::pair{256u, 0u}, std::pair{0u, 82u}}) {
        try {
            sky.sample(0, point.first, point.second);
            return 11;
        } catch (const std::out_of_range&) {}
    }

    // Independent Pillow decode of the level-000 PCX, rows 0 through 78.
    woe_test::Digest digest;
    for (unsigned y = 3; y < 82; ++y) {
        for (unsigned x = 0; x < 512; ++x) {
            const unsigned heading = 4095 - 8 * x;
            const auto index = sky.sample(heading, 0, y);
            digest.byte(index);
            if (index != sky.sample(heading-7, 1, y)) return 1;
            // Shift the origin back 127 samples, crossing the 511/0 seam.
            const unsigned shifted = (heading + 127 * 8) & 4095;
            if (index != sky.sample(shifted, 254, y) || index != sky.sample(shifted, 255, y)) return 2;
        }
    }
    if (digest.value != 0x1c90a575fa191222ull) return 3;
    // Untranslated VGA indices from the original plane pass at 202A:0919.
    woe_test::Digest prefix_digest;
    for (unsigned y = 0; y < 3; ++y)
        for (unsigned x = 0; x < 256; ++x)
            prefix_digest.byte(sky.sample(0xee8, x, y));
    if (prefix_digest.value != 0xaf9b3fea10a62089ull) return 3;

    for (unsigned number = 1; number < 12; ++number)
        Panorama::load(Level::load(archive, number, library.size()).panorama_stream(), archive);

    const auto pose = initial_camera_pose(level);
    const auto forward = CameraProjection::load(archive).rays(pose)[128];
    const auto palette = NormalPalette::load(archive, dir / "WOE.EXE");
    TextureSlots textures(256);
    for (unsigned i = 0; i < textures.size(); ++i) textures[i] = library.read(level.library_offset(i));
    // One opaque texel in the otherwise transparent tile in cell (34,123).
    textures.at(0).value().indices.at(3193) = 45;
    VisitedCells visited;
    for (auto& cell : visited) cell.store(false);
    visited[123*128+34].store(true);
    WallFrame frame{std::vector<std::uint32_t>(256*164), std::vector<WallHit>(256),
                    std::vector<std::uint8_t>(256*82)};
    frame.hits[1].kind = 3;
    frame.hits[1].scale = 78;
    vortex::first_person::RenderWorkers workers(4);
    const auto draw = [&] {
        render_horizontal_planes(archive,level,palette,textures,sky,pose,forward,visited,workers,frame);
    };
    const auto rejected = [&] {
        try {
            draw();
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    frame.hits.emplace_back();
    if (!rejected()) return 7;
    frame.hits.pop_back();
    frame.pixels.pop_back();
    if (!rejected()) return 8;
    frame.pixels.push_back(0);
    frame.ceiling_zero.pop_back();
    if (!rejected()) return 9;
    frame.ceiling_zero.push_back(0);
    draw();
    auto color = [&](int i) {
        const auto rgb = palette.rgb8(i);
        return vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2]);
    };
    constexpr int row = 3*256;
    if (!frame.ceiling_zero[row] || frame.pixels[row] != color(125)) return 4;
    if (frame.ceiling_zero[row+1] || frame.pixels[row+1] != 0) return 5;
    if (frame.ceiling_zero[row+2] || frame.pixels[row+2] != color(45)) return 6;

    const auto expected = frame.pixels;
    frame.pixels.assign(expected.size(), 0);
    frame.ceiling_zero.clear(); // Still has storage, but no mask was requested.
    draw();
    if (frame.pixels != expected || !frame.ceiling_zero.empty()) return 10;
}
