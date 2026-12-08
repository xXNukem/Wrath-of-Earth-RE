#include "render/panels/level_panels.h"
#include <algorithm>
#include <stdexcept>
#include "door_render_cycle.h"
#include <iostream>

namespace {
std::uint64_t hash(const woe::WallFrame &frame, bool indices) {
    std::uint64_t value = 14695981039346656037ull;
    for (auto pixel : frame.pixels) {
        for (int shift = 24; shift >= (indices ? 24 : 8); shift -= 8)
            value = (value ^ ((pixel >> shift) & 255)) * 1099511628211ull;
    }
    return value;
}
// FNV-1a of all 256x164 VGA indices, captured at N_NORM:0015h.
void dos_cycles(woe::LevelAssets& assets, woe::LevelRenderer& scene) {
    auto replay = [&](woe::CameraPose pose, std::size_t leaf,
                      const std::array<std::uint64_t,9>& references) {
        door_test::cycle(assets, scene, pose, leaf, [&](woe::CameraPose camera, int phase) {
            if (hash(scene.render(camera), true) != references[phase])
                throw std::runtime_error("DOS frame mismatch at leaf " + std::to_string(leaf) +
                                         ", travel " + std::to_string(4 * phase));
        });
    };
    replay(door_test::vertical, 50, {
        0xd51da3d9107d1ce2ull, 0x77ca258f6b7ba295ull, 0x3ee1ffc30e27e69full,
        0x63cfeb19a2cf7f5full, 0x1f49cb84059adecfull, 0xf7f7c842c1ab3843ull,
        0x9a50b37dd6483d71ull, 0x926cdf1ebe30a92full, 0xe00ded63b1a34ffdull});
    replay(door_test::lateral, 78, {
        0xaa15d43961a1a322ull, 0xc4b2565cd744f5a1ull, 0x6e024e77422579eaull,
        0x5c9daa5272217382ull, 0x5c014ca5a8b62ff2ull, 0xc4c6c1a5570ed1b2ull,
        0x603a07167c6b16b6ull, 0x073531396f61184aull, 0x208179476eb7f23eull});
}

void depth_and_order(const woe::LevelAssets &assets) {
    // The IM-016D window at list offset 3E7h. Its projection runs from
    // F7.1FCDh to E4.5062h, over 19 columns, in descending screen order.
    woe::VisitedCells visible{};
    for (auto &cell : visible)
        cell.store(false);
    visible[114 * 128 + 39].store(true);
    const auto pose = woe::initial_camera_pose(assets.level);
    const auto forward = assets.camera.direction(pose.heading);
    woe::LevelPanels panels;
    woe::SpriteScratch scratch;
    vortex::sprites::Bank bank;
    auto &image = bank.images.emplace_back();
    image.texture.width = image.texture.height = 64;
    image.indices.assign(4096, 250);
    std::vector<woe::WorldSprite> sprites;
    std::vector<woe::WallHit> hits(256);
    auto draw = [&](std::size_t cellCount) {
        const auto &cols = panels.prepare(assets, visible, {bank, sprites, cellCount}, pose, forward,
                                          woe::Viewport{}, woe::Shading::unshaded, hits, scratch);
        std::vector<int> frame(256 * 164, -1);
        for (unsigned x = 0; x < cols.size(); ++x)
            for (const auto &span : cols[x])
                for (int y = span.begin; y < span.end; ++y)
                    frame[y * 256 + x] = int(span.offset);
        return frame;
    };
    const auto window = draw(0);
    if (std::none_of(window.begin(), window.end(), [](int c) { return c >= 0; }))
        throw std::runtime_error("Missing initial window");
    const int firstDepth = 0x8bb5d, lastDepth = 0x9a41c;
    const int step = int((std::int64_t(lastDepth - firstDepth) * ((1 << 26) / 19)) >> 26);
    for (int i = 0; i < 19; ++i) {
        hits[247 - i].kind = 1;
        hits[247 - i].depth = firstDepth + i * step;
    }
    const auto hidden = draw(0);
    if (std::any_of(hidden.begin(), hidden.end(), [](int c) { return c >= 0; }))
        throw std::runtime_error("Primary tie exposed panel");
    for (auto &hit : hits)
        ++hit.depth;
    if (draw(0) != window)
        throw std::runtime_error("Panel depth phase");
    hits.assign(256, {});
    sprites.push_back({39 * 65536, 114 * 65536 + 32768, 0, 0, 0, {}, false, {}});
    const auto cell = draw(1), entity = draw(0);
    int opaque = 0, holes = 0;
    for (std::size_t i = 0; i < window.size(); ++i) {
        if (entity[i] != 250)
            continue;
        if (window[i] >= 0) {
            if (cell[i] != window[i])
                throw std::runtime_error("Panel insertion tie");
            ++opaque;
        } else if (cell[i] == 250)
            ++holes;
    }
    if (!opaque || !holes)
        throw std::runtime_error("Missing panel/sprite overlap");
}

} // namespace
int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    auto assets = woe::LevelAssets::load(argv[1]);
    depth_and_order(assets);
    // IM-016D initial-after, before HUD, with the original DAC and all nodes.
    {
        woe::LevelRenderer scene(assets, 2);
        if (hash(scene.render(), false) != 0xcc22c48c6eb20dfaull)
            return 1;
    }
    for (unsigned i = 0; i < 256; ++i)
        assets.planes.colors[i] = (i << 24) | 255;
    woe::LevelRenderer scene(assets, 2);
    dos_cycles(assets, scene);
    const auto full = scene.render();
    const auto isolated =
        scene.render({}, woe::Shading::original_static, nullptr, woe::LevelObjects::sprites_only);
    unsigned changed = 0;
    for (std::size_t i = 0; i < full.pixels.size(); ++i)
        changed += full.pixels[i] != isolated.pixels[i];
    std::cout << changed << " changed indices, complete/isolated hashes " << std::hex << hash(full, true)
              << " / " << hash(isolated, true) << '\n';
    return !(changed == 206 && hash(full, true) == 0xb564b7318b394c95ull &&
             hash(isolated, true) == 0xde911448ef0f5d3cull);
}
