#include "game/sprite_preparation.h"
#include "resources/rsc_archive.h"
#include <iostream>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
}

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("Expected shading archive");
    woe::RscArchive archive(argv[1]);
    woe::ShadeTables shades(archive);
    vortex::sprites::Bank bank;
    vortex::sprites::Image image;
    image.texture.width = image.texture.height = 64;
    image.indices.resize(4096, 0x20);
    bank.images.resize(10, image);
    std::array<std::uint32_t, woe::scene_width> primary;
    primary.fill(UINT32_MAX);
    woe::CameraPose pose{0, 0, 0};
    woe::ColumnRay forward{0, 65536, 0};
    woe::WorldSprite near{65536, 0, 2, 0, 17, {}, false, {}};
    auto far = near;
    far.x *= 4;
    far.base = 3;
    auto tied = near;
    tied.group = 1;
    auto run = [&](std::vector<woe::WorldSprite> input) {
        return woe::prepare_sprites(bank, input, pose, forward, primary, shades);
    };
    auto batch = run({near, far, tied});
    check(batch.size() == 3 && batch[0].depth == 262144 && batch[0].image == 3 &&
          batch[1].image == 2 && batch[2].image == 3, "Stable far-to-near order");
    const auto& p = batch[1];
    check(p.half_size == 91 && p.first_row == 0 && p.past_row == 164 &&
          p.columns.size() == 182, "One-cell size and horizon");
    check(p.columns[0].screen_x == 128 && p.columns[0].source_x == 31 &&
          p.columns[1].screen_x == 129 && p.columns[1].source_x == 32 &&
          p.columns[2].source_x == 31 && p.columns.back().source_x == 63, "Magnified pairs");
    check(batch[0].half_size == 22 && batch[0].first_row == 59 &&
          batch[0].past_row == 105 && batch[0].columns.size() == 44 &&
          batch[0].columns[4].source_x == 28, "Reduced pairs");
    check(!p.output_index(shades, 0, 0, 0) && p.output_index(shades, 0x20, 0, 0) == 0x21,
          "Transparent and translated samples");
    primary[128] = near.x;
    primary[129] = near.x - 1;
    primary[127] = near.x + 1;
    auto clipped = run({near}).at(0);
    check(clipped.columns.size() == 180 && clipped.columns.front().screen_x == 127,
          "Per-column strict primary depth");
    primary.fill(UINT32_MAX);
    near.x = 0x54b5;
    check(run({near}).empty(), "Near rejection");
    ++near.x;
    auto edge = run({near}).at(0);
    check(edge.columns.size() == 256 && edge.half_size == 275, "Inclusive near plane and viewport clipping");
    near.x = 0x5b0001;
    check(run({near}).empty(), "Zero integer scale");
    near.x = 65536;
    near.y = 1;
    check(run({near}).at(0).columns.front().screen_x == 127, "Negative fractional lateral");
    near.orientation = 1;
    near.base = 0;
    pose.heading = 255;
    check(run({near}).at(0).image == 7, "Orientation wrap");
    pose.heading = 256;
    near.group = 33;
    near.alternate = true;
    near.light = 33;
    near.live_table = 1;
    auto alternate = run({near}).at(0);
    check(alternate.image == 8 && alternate.shade_table == 1 &&
          alternate.output_index(shades, 0x20, 0, 1) == 255 &&
          !alternate.output_index(shades, 0x20, 0, 0) &&
          !alternate.output_index(shades, 0, 1, 0), "Directional group and alternate output");
    near.x = 131073;
    near.y = -1;
    forward = {256, 60000, 25000};
    check(run({near}).at(0).depth == 119999, "Floor each signed product before addition");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
