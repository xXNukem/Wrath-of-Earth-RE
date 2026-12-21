#include "play_fixture.h"
#include "render/lighting/scene.h"
#include "test_check.h"
#include "test_video.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <SDL3/SDL_scancode.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
namespace fs = std::filesystem;
using Pixels = std::vector<std::uint32_t>;

struct View {
    const char* name;
    unsigned x, y;
    std::uint16_t heading;
    unsigned action{};
    unsigned level{};
};
constexpr View views[]{{"blackout", 27, 116, 3072},     {"wall", 27, 113, 0},
                       {"room", 50, 54, 2048},          {"corridor", 43, 35, 2048},
                       {"door", 18, 58, 3072, 1},       {"actor", 88, 11, 1024},
                       {"pickup", 51, 92, 3072},        {"repeat", 27, 116, 3072, 2},
                       {"enemy", 95, 13, 3072, 3},      {"rocket", 27, 116, 3072, 4},
                       {"discharge", 74, 39, 3072, 5},  {"bulkhead", 18, 58, 3072},
                       {"fire001", 23, 73, 2048, 0, 1}, {"fire002", 15, 95, 0, 0, 2},
                       {"fire003", 80, 42, 3072, 0, 3}, {"fire004", 121, 74, 3072, 0, 4},
                       {"fire005", 80, 48, 3218, 0, 5}, {"fire006", 52, 67, 2048, 0, 6},
                       {"fire007", 64, 83, 0, 0, 7},    {"fire008", 24, 90, 3072, 0, 8},
                       {"fire009", 61, 20, 2180, 0, 9}, {"fire00A", 6, 117, 2048, 0, 10},
                       {"fire00B", 41, 64, 2048, 0, 11}};

void save(const fs::path& path, const Pixels& pixels) {
    std::ofstream out(path, std::ios::binary);
    for (auto pixel : pixels)
        for (auto shift : {24, 16, 8})
            out.put(char(pixel >> shift));
    require(bool(out), "Sequence write");
}
struct Frame {
    unsigned tick;
    std::size_t random;
    unsigned health;
    std::uint64_t state;
    Pixels pixels;
};

std::vector<Frame> replay(const fs::path& root, const View& view, bool dynamic, [[maybe_unused]] bool gpu,
                          const fs::path& folder) {
    const CameraPose pose{view.x * 65536 + 32768, view.y * 65536 + 32768, view.heading};
    PlaySession session(root);
    Helmet helmet(root, Viewport(1));
#ifdef WOE_GPU
    std::optional<MetalFrames> metal;
    if (gpu && dynamic) metal.emplace(helmet);
#endif
    PlayLevel play(root, view.level, pose, 4, 1, session, helmet.shared_bank());
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    auto& world = play.assets.level;
    auto& shots = world.projectiles;
    auto& sim = play.simulation;
    auto& scene = play.scene;
    hud.state.shades = &play.assets.shade_tables;
    for (unsigned i = 0; i < 1200 && sim.modal(); ++i) {
        woe_test::tap(sim, SDL_SCANCODE_SPACE);
        sim.advance_demo(4);
        hud.campaign.presented();
    }
    require(!sim.modal(), "Briefing did not finish");
    sim.relocate(pose, 0);
    woe_test::tap(sim, SDL_SCANCODE_F2);
    for (int i = 0; i < 40; ++i)
        hud.advance_instruments(4, world, pose);
    session.weapons.advance(400);
    woe_test::tap(sim, SDL_SCANCODE_1);
    play.set_dynamic_lighting(dynamic);
#ifdef WOE_GPU
    if (metal) scene.initialize_gpu(metal->device.get());
#endif
    std::vector<Frame> frames;
    const auto capture = [&](unsigned tick) {
        const auto rng = session.random.position();
        auto pixels = scene.render(pose).pixels;
        require(rng == session.random.position(), "Rendering advanced RNG");
        hud.state.weaponGain = scene.weapon_gain();
        helmet.update(world, pose, play.assets.camera.direction(pose.heading), 0, tick, hud.state);
        const auto& output = helmet.compose(pixels);
#ifdef WOE_GPU
        if (metal) {
            scene.render_gpu(metal->world.colorTarget(), pose);
            metal->compare(metal->world.colorTarget(), scene_width, scene_height, pixels);
            metal->compare_overlay(helmet, output);
        }
#endif
        if (!folder.empty()) {
            const auto name = folder / (std::string(view.name) + "-" + (dynamic ? "lit" : "dos") + "-" +
                                        std::to_string(tick));
            save(name.string() + ".rgb", output);
            save(name.string() + ".world", pixels);
        }
        // Change just the held-object response, leaving scene and overlay
        // inputs at exactly the same instant. Capture the counterfactual too.
        if (dynamic) {
            const auto illuminated = output;
            hud.state.weaponGain = 0;
            helmet.update(world, pose, play.assets.camera.direction(pose.heading), 0, tick, hud.state);
            const auto& neutral = helmet.compose(pixels);
            if (tick == 1 && std::string(view.name) == "blackout")
                require(illuminated != neutral, "Missing weapon response");
            if (!folder.empty())
                save(folder / (std::string(view.name) + "-lit-" + std::to_string(tick) + ".neutral"),
                     neutral);
            if (!folder.empty()) {
                // Isolate only RGB combat energy. Native combat shading, the
                // projectile sprites, palette and simulation remain unchanged.
                vdl::Diagnostics controls;
                controls.combat = false;
                scene.inspect_lighting(controls);
                const auto calm = scene.render(pose).pixels;
                save(folder / (std::string(view.name) + "-lit-" + std::to_string(tick) + ".calm"), calm);
                scene.inspect_lighting({});
            }
        }
        std::uint64_t state = session.weapons.reload_ticks();
        for (const auto& shot : shots.records())
            for (auto value :
                 {unsigned(shot.x), unsigned(shot.y), unsigned(shot.life), unsigned(shot.impact)})
                state = state * 16777619u + value;
        frames.push_back(
            {tick, session.random.position(), unsigned(session.player.health), state, std::move(pixels)});
        shots.presented();
    };
    capture(0);
    if (view.action == 3)
        require(shots.fire_actor(17, world.actor(17), play.assets.actors.projectile(7), pose),
                "Actor launch");
    else if (view.action == 4)
        require(shots.fire_scripted({pose.x, pose.y - 65536, pose.heading}, play.assets.actors.projectile(4)),
                "Launcher");
    else if (view.action == 1)
        require(world.doors.use(50), "Door activation");
    else if (view.action != 5) {
        woe_test::tap(sim, SDL_SCANCODE_RCTRL);
        require(!shots.records().empty(), "Condenser launch");
    }
    if (dynamic && std::string(view.name) == "blackout") {
        vdl::Diagnostics isolate;
        isolate.combat = false;
        scene.inspect_lighting(isolate);
        const auto control = scene.render(pose).pixels;
        scene.inspect_lighting({});
        const auto flash = scene.render(pose).pixels;
        require(flash != control && flash != frames.front().pixels, "Missing combat delta");
        require(scene.render(pose).pixels == flash, "Paused flash changed");
    }
    bool travelled = false, exploded = false;
    for (unsigned tick = 1; tick <= 401; ++tick) {
        if (tick % 4 == 1 && tick > 1) {
            shots.advance_clock(4);
            session.weapons.advance(4);
            if (view.action == 1) world.doors.update(4, 18, 59);
            if (view.action == 5) world.update_periodic(4, pose);
            if (view.action == 2 && tick == 125) woe_test::tap(sim, SDL_SCANCODE_RCTRL);
            shots.advance(world, 4, pose);
            if (view.action == 4) {
                for (const auto& shot : shots.records()) {
                    travelled |= !shot.impact && shot.y < pose.y - 65536;
                    exploded |= travelled && shot.impact;
                }
            }
        }
        if (tick == 1 || tick == 9 || tick == 21 || tick == 33 || tick == 49 || tick == 65 || tick == 97 ||
            tick == 125 || tick == 149 || tick == 193 || tick == 225 || tick == 401)
            capture(tick);
    }
    if (view.action == 4) require(travelled && exploded, "Rocket did not reach wall");
    if (dynamic && view.action != 5) require(shots.flashes().empty(), "Pulse retained after decay");
    if (dynamic && std::string(view.name) == "blackout")
        require(frames.back().pixels == frames.front().pixels, "Blackout did not return");
    return frames;
}

void sequence(const fs::path& root, const View& view, bool gpu, const fs::path& folder) {
    auto original = replay(root, view, false, false, folder);
    auto lit = replay(root, view, true, gpu, folder);
    require(original.size() == lit.size(), "Frame count");
    for (unsigned i = 0; i < lit.size(); ++i) {
        const auto& a = original[i];
        const auto& b = lit[i];
        require(a.tick == b.tick && a.random == b.random && a.state == b.state && a.health == b.health,
                "Simulation diverged");
        unsigned count = 0;
        for (unsigned j = 0; j < a.pixels.size(); ++j)
            count += a.pixels[j] != b.pixels[j];
        std::cout << view.name << ' ' << a.tick << ' ' << count << ' ' << a.random << ' ' << a.state << '\n';
        if (i == 1 && std::string(view.name) == "blackout")
            require(count > 4000, "Flash missing from dark world");
    }
}
}
int main(int argc, char** argv) try {
    require(argc >= 3, "Expected resource path, cpu|gpu and optional capture directory");
    const bool gpu = std::string(argv[2]) == "gpu";
    TestVideo video(gpu);
    const auto folder = argc > 3 ? fs::u8path(argv[3]) : fs::path{};
    if (!folder.empty()) fs::create_directories(folder);
    for (const auto& v : views)
        sequence(fs::u8path(argv[1]), v, gpu, folder);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
