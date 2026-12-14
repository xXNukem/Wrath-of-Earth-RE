#include "test_check.h"
#include "render/sprites/sprite_preparation.h"
#include "resources/shade_tables.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <vector>

int main(int argc, char** argv) try {
    using woe_test::require;
    if (argc != 2) throw std::runtime_error("Expected shading archive");
    woe::RscArchive archive(argv[1]);
    woe::ShadeTables shades(archive);
    vortex::sprites::Bank bank;
    vortex::sprites::Image image;
    image.texture.width = image.texture.height = 64;
    image.indices.resize(4096, 0x20);
    bank.images.resize(10, image);
    std::vector<std::uint32_t> primary(woe::scene_width);
    std::fill(primary.begin(), primary.end(), UINT32_MAX);
    woe::CameraPose pose{0, 0, 0};
    woe::ColumnRay forward{0, 65536, 0};
    woe::WorldSprite near{65536, 0, 2, 0, 17, {}, false, {}};
    auto far = near;
    far.x *= 4;
    far.base = 3;
    auto tied = near;
    tied.group = 1;
    woe::SpriteScratch scratch;
    auto run = [&](const std::vector<woe::WorldSprite>& input) {
        scratch.prepare(woe::sprite_projection(pose,forward,woe::Viewport{}),primary,shades.lighting(),
                        woe::actor_batch(bank,input,pose));
        return scratch.billboards();
    };
    auto batch = run({near, far, tied});
    require(batch.size() == 3 && batch[0].depth == 262144 && batch[0].image == 3 &&
          batch[1].image == 2 && batch[2].image == 3, "Stable far-to-near order");
    const auto& p = batch[1];
    require(p.half_size == 91 && p.first_row == 0 && p.past_row == 164 &&
          p.columns.size() == 182, "One-cell size and horizon");
    require(p.columns[0].screen_x == 128 && p.columns[0].source_x == 31 &&
          p.columns[1].screen_x == 129 && p.columns[1].source_x == 32 &&
          p.columns[2].source_x == 31 && p.columns.back().source_x == 63, "Magnified pairs");
    require(batch[0].half_size == 22 && batch[0].first_row == 59 &&
          batch[0].past_row == 105 && batch[0].columns.size() == 44 &&
          batch[0].columns[4].source_x == 28, "Reduced pairs");
    require(!p.style.index(0, 0, 0) && p.style.index(0x20, 0, 0) == 0x21,
          "Transparent and translated samples");
    primary[128] = near.x;
    primary[129] = near.x - 1;
    primary[127] = near.x + 1;
    auto clipped = run({near}).at(0);
    require(clipped.columns.size() == 180 && clipped.columns.front().screen_x == 127,
          "Per-column strict primary depth");
    std::fill(primary.begin(), primary.end(), UINT32_MAX);
    near.x = 0x54b5;
    require(run({near}).empty(), "Near rejection");
    ++near.x;
    auto edge = run({near}).at(0);
    require(edge.columns.size() == 256 && edge.half_size == 275, "Inclusive near plane and viewport clipping");
    near.x = 0x5b0001;
    require(run({near}).empty(), "Zero integer scale");
    near.x = 65536;
    near.y = 1;
    require(run({near}).at(0).columns.front().screen_x == 127, "Negative fractional lateral");
    near.orientation = 1;
    near.base = 0;
    pose.heading = 255;
    require(run({near}).at(0).image == 7, "Orientation wrap");
    pose.heading = 256;
    near.group = 33;
    near.alternate = true;
    near.light = 33;
    near.live_table = 1;
    auto alternate = run({near}).at(0);
    require(alternate.image == 8 && alternate.style.translation == shades.translation(1) &&
          alternate.style.index(0x20, 0, 1) == 255 &&
          !alternate.style.index(0x20, 0, 0) &&
          !alternate.style.index(0, 1, 0), "Directional group and alternate output");
    near.x = 131073;
    near.y = -1;
    forward = {256, 60000, 25000};
    require(run({near}).at(0).depth == 119999, "Floor each signed product before addition");
    for (int scale = 2; scale <= 5; ++scale) {
        const woe::Viewport view(scale);
        primary.assign(view.width(), UINT32_MAX);
        auto project = [&](unsigned x, unsigned y) {
            const woe::CameraPose camera{x,y,0};
            const std::vector<woe::WorldSprite> input{far};
            scratch.prepare(woe::sprite_projection(camera,{0,65536,0},view),primary,shades.lighting(),
                            woe::actor_batch(bank,input,camera));
            return scratch.billboards().at(0);
        };
        auto start = project(0,0);
        int left = start.columns.front().screen_x;
        int top = start.first_row;
        for (unsigned step = 1; step <= 64; ++step) {
            auto lateral = project(0,step * 96);
            int next = lateral.columns.front().screen_x;
            require(next >= left && next <= left + 1, "Subpixel lateral camera motion");
            left = next;
            auto approach = project(step * 256,0);
            require(approach.first_row <= top && approach.first_row >= top - 1,
                  "Gradual projected scale during approach");
            top = approach.first_row;
        }
        require(left > start.columns.front().screen_x && top < start.first_row,
              "Camera trajectories must move both edges");
        bool horizontal = false, vertical = false;
        for (std::size_t n = 1; n < start.columns.size(); ++n)
            if (start.columns[n].screen_x % scale && start.columns[n].source_x != start.columns[n-1].source_x)
                horizontal = true;
        for (std::size_t n = 1; n < start.source_rows.size(); ++n)
            if ((start.first_row + n) % scale && start.source_rows[n] != start.source_rows[n-1])
                vertical = true;
        require(horizontal && vertical, "Texels change within logical pixel blocks on both axes");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
