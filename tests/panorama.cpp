#include "render/planes/horizontal_planes.h"
#include "render/frame.h"
#include "world/level.h"
#include "resources/normal_palette.h"
#include "resources/panorama.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/render_workers.h>

int main(int, char** argv) {
    using namespace woe;
    const std::filesystem::path dir = argv[1];
    RscArchive archive(dir / "WOE.RSC");
    TextureLibrary library(dir / "WOE.LIB");
    const auto level = Level::load(archive, 0, library.size());
    const auto sky = Panorama::load(level.panorama_stream(), archive);

    // Independent Pillow decode of the level-000 PCX, rows 0 through 78.
    std::uint64_t digest = 14695981039346656037ull;
    for (unsigned y = 3; y < 82; ++y) {
        for (unsigned x = 0; x < 512; ++x) {
            const unsigned heading = 4095 - 8 * x;
            const auto index = sky.sample(heading, 0, y);
            digest = (digest ^ index) * 1099511628211ull;
            if (index != sky.sample(heading-7, 1, y)) return 1;
            // Shift the origin back 127 samples, crossing the 511/0 seam.
            const unsigned shifted = (heading + 127 * 8) & 4095;
            if (index != sky.sample(shifted, 254, y) || index != sky.sample(shifted, 255, y)) return 2;
        }
    }
    if (digest != 0x1c90a575fa191222ull) return 3;
    // Untranslated VGA indices from the original plane pass at 202A:0919.
    std::uint64_t prefix_digest = 14695981039346656037ull;
    for (unsigned y = 0; y < 3; ++y)
        for (unsigned x = 0; x < 256; ++x)
            prefix_digest = (prefix_digest ^ sky.sample(0xee8,x,y)) * 1099511628211ull;
    if (prefix_digest != 0xaf9b3fea10a62089ull) return 3;

    for (unsigned number = 1; number < 12; ++number)
        Panorama::load(Level::load(archive, number, library.size()).panorama_stream(), archive);

    const auto pose = initial_camera_pose(level);
    const auto forward = CameraProjection::load(archive).rays(pose)[128];
    const auto palette = NormalPalette::load(archive, dir / "WOE.EXE");
    TextureSlots textures(256);
    for (unsigned i = 0; i < textures.size(); ++i) textures[i] = library.read(level.library_offset(i));
    // One opaque texel in the otherwise transparent tile in cell (34,123).
    textures[0]->indices[3193] = 45;
    VisitedCells visited;
    for (auto& cell : visited) cell.store(false);
    visited[123*128+34].store(true);
    WallFrame frame{std::vector<std::uint32_t>(256*164), std::vector<WallHit>(256),
                    std::vector<std::uint8_t>(256*82)};
    frame.hits[1].kind = 3;
    frame.hits[1].scale = 78;
    vortex::first_person::RenderWorkers workers(4);
    render_horizontal_planes(archive,level,palette,textures,sky,pose,forward,visited,workers,frame);
    auto color = [&](int i) {
        const auto rgb = palette.rgb8(i);
        return vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2]);
    };
    constexpr int row = 3*256;
    if (!frame.ceiling_zero[row] || frame.pixels[row] != color(125)) return 4;
    if (frame.ceiling_zero[row+1] || frame.pixels[row+1] != 0) return 5;
    if (frame.ceiling_zero[row+2] || frame.pixels[row+2] != color(45)) return 6;
}
