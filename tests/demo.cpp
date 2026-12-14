#include "app/demo.h"
#include "app/play_level.h"
#include "render/hud_state.h"
#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"
#include "resources/sound.h"
#include "test_check.h"

#include <SDL3/SDL_scancode.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
using woe_test::require;

void records(woe::RscArchive& archive) {
    const auto valid = archive.read("00.DAT");
    const auto reject = [](std::vector<std::uint8_t> bytes) {
        woe_test::expect_rejection<std::runtime_error>([&] { woe::Demo demo(std::move(bytes)); },
                                                       "Accepted invalid 00.DAT");
    };
    require(valid.size() == 32054, "Recording size");
    require(woe::Demo(valid).duration_ticks() == 76769, "Recorded PIT duration");
    for (const auto offset : {0, 2, 4, 5, 6, 8, 9, 10, 11, 13, 32048}) {
        auto bytes = valid;
        bytes[offset] ^= 0xff;
        reject(std::move(bytes));
    }
    auto truncated = valid;
    truncated.pop_back();
    reject(std::move(truncated));
}

void field_guide(const std::filesystem::path& directory, woe::RscArchive& archive) {
    const auto exe = directory / "WOE.EXE";
    const auto resources = woe::HudResources::load(archive,exe);
    woe::DemoGuide guide(archive,resources,exe);
    unsigned sounds = 0;
    guide.onSound = [&](woe::Sound cue) {
        require(cue.key == woe::sound_key('S','L') && cue.tag == 0x3f, "Guide sound");
        ++sounds;
    };

    // 0866:10A3h with the first description complete. The DOS screenshot
    // and the live demo can have different portrait and lamp phases.
    bool matched = false;
    for (int tick = 0; tick < 2800; ++tick) {
        require(guide.tick(), "First guide entry");
        if (tick >= 1600 && tick % 40 == 0) {
            std::uint64_t hash = 14695981039346656037ull;
            for (const auto pixel : guide.image()) hash = (hash ^ pixel) * 1099511628211ull;
            if (hash == 0x40dfe0e2894c2225ull) matched = true;
        }
    }
    require(matched && sounds == 334, "DOS field guide image or glyph count");
    const auto turn = [&](SDL_Scancode key, unsigned destination) {
        guide.key(key);
        for (unsigned i = 0; i < 5000 && guide.page() != destination; ++i)
            require(guide.tick(), "Guide navigation");
        require(guide.page() == destination, "Guide page wrap");
    };
    turn(SDL_SCANCODE_PAGEDOWN,15);
    turn(SDL_SCANCODE_PAGEUP,0);
    guide.key(SDL_SCANCODE_ESCAPE);
    unsigned elapsed = 0;
    while (guide.tick() && elapsed < 3000) ++elapsed;
    require(elapsed > 1400 && elapsed < 3000 && !guide.tick(), "Escape waits for guide text");

    woe::DemoGuide autoplay(archive,resources,exe);
    unsigned pages = 0;
    for (unsigned tick = 0; tick < 180000 && autoplay.tick(); ++tick) pages |= 1u << autoplay.page();
    require(pages == 0xffff && !autoplay.tick(), "All sixteen field guide pages");
}

struct Observation {
    woe::CameraPose pose;
    std::size_t records;
    std::uint64_t ticks;
};

Observation playback(const std::filesystem::path& directory, unsigned fps, bool historical) {
    woe::PlaySession session(directory);
    woe::PlayLevel level(directory, 2, {}, 1, 1, session);
    auto& simulation = level.simulation;
    if (historical) simulation.replay_cell_animations(false);
    auto& archive = level.assets.archive();
    const auto resources = woe::HudResources::load(archive, directory / "WOE.EXE");
    auto& hud = level.hud.emplace(resources,session.random,session.player,simulation.sonar,archive);
    simulation.attach_hud(hud);
    woe::Demo demo(archive);
    constexpr std::uint64_t second = 1000000000;
    require(demo.advance(simulation, 0), "Demo entry");
    require(demo.advance(simulation, 46'000'000) && !demo.frames_played(), "Early 00.DAT frame");
    require(demo.advance(simulation, 47'000'000) && demo.frames_played() == 1, "First 00.DAT frame");
    demo.suspend();
    require(demo.advance(simulation, 10*second) && demo.frames_played() == 1, "Resume after suspension");
    std::vector<std::uint32_t> pixels;
    std::size_t lastFrame = 0;
    const auto start = simulation.pose();
    bool passedFirstTurn = false;
    for (std::uint64_t frame = 1; frame <= 301*fps; ++frame) {
        const auto now = 10*second + frame*second/fps;
        simulation.set_use_targets(level.scene.use_targets());
        if (!demo.advance(simulation, now)) break;
        if (lastFrame == demo.frames_played()) continue;
        lastFrame = demo.frames_played();
        if (lastFrame == 39)
            require(hud.state.mode == woe::HudMode::automap, "First F6 action");
        // The DOS counter and pose were sampled separately. Require the exact
        // sampled pose along the trajectory, without assigning a frame to it.
        const auto view = simulation.pose();
        if (view.x == 0x6f0e00 && view.y == 0x7d9a00 && view.heading == 0x8e4) passedFirstTurn = true;
        level.scene.render_into(pixels, simulation.pose(), woe::Shading::original_static,
                                simulation.item_animation_ticks());
        simulation.update_sight(level.scene.sight_candidates());
        simulation.prepare_item_readouts(level.scene.use_targets());
        level.assets.level.projectiles.presented();
        hud.campaign.presented();
    }
    const auto pose = simulation.pose();
    // The DOS run reaches 0D53h with zero health before the sentinel.
    // The exact combat trajectory after the first encounters is still open.
    require(pose.x != start.x && pose.y != start.y && pose.heading != start.heading, "Demo movement");
    if (historical) {
        require(passedFirstTurn && demo.frames_played() < 5340, "Demo termination");
        require(simulation.game_result() == 2 && session.player.dead(), "Demo ended without defeat");
    } else {
        // The DOS animation pass takes 32 gameplay draws per pulse in 002.
        // This is the new native trajectory. The exact DOS ending is still open.
        require(passedFirstTurn && demo.frames_played() == 5340 && !simulation.game_result() &&
                session.player.health == 18175 && session.random.position() == 377, "Demo cell playback");
    }
    std::cout << fps << " FPS, " << demo.frames_played() << " records, " << simulation.elapsed_ticks()
              << " gameplay ticks, pose " << pose.x << " " << pose.y << " " << pose.heading
              << '\n';
    require(!demo.advance(simulation, 312*second), "Demo completion is final");
    return {pose, demo.frames_played(), simulation.elapsed_ticks()};
}
}

int main(int argc, char** argv) try {
    require(argc == 2, "Expected original resource directory");
    const std::filesystem::path directory(argv[1]);
    woe::RscArchive archive(directory / "WOE.RSC");
    records(archive);
    field_guide(directory,archive);
    for (bool historical : {false,true}) {
        const auto low = playback(directory, 30, historical);
        const auto high = playback(directory, 144, historical);
        require(low.ticks == high.ticks && low.records == high.records, "Render-dependent demo duration");
        require(low.pose.x == high.pose.x && low.pose.y == high.pose.y && low.pose.heading == high.pose.heading,
                "Render-dependent demo pose");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
