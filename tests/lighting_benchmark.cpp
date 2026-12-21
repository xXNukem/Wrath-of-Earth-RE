#include <cstdlib>
#include <fstream>
#include "app/play_level.h"
#include "metal_frames.h"
#include "play_fixture.h"
#include "render/lighting/scene.h"
#include "test_check.h"
#include "test_video.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>
#ifdef __APPLE__
#include <sys/resource.h>
#endif

namespace {
using namespace woe;
using woe_test::require;
using woe_test::require_sdl;

long peak_memory() {
#ifdef __APPLE__
    rusage data{};
    if (getrusage(RUSAGE_SELF, &data) == 0) return data.ru_maxrss / 1024;
#endif
    return -1;
}

Viewport projection(int w, int h) {
    if (w == 0 && h == 0) {
        const auto* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
        require_sdl(mode);
        w = int(std::lround(mode->w * mode->pixel_density));
        h = int(std::lround(mode->h * mode->pixel_density));
    }
    if (w == 320 && h == 240) return Viewport{};
    return Viewport::expanded(w, h, w % 4 || h % 2 ? 1 : 2, 100, false);
}

struct Scenario {
    const char* name;
    unsigned x, y;
    std::uint16_t heading;
    unsigned level{};
};
constexpr Scenario scenarios[]{
    {"fixture", 18, 51, 2048},    {"dark", 27, 116, 3072},   {"tubes", 86, 35, 2048},
    {"exterior", 33, 123, 3816},  {"window", 65, 83, 0, 7},  {"dense", 69, 95, 2143, 5},
    {"alien", 41, 64, 2048, 11},  {"turn", 18, 51, 2048},    {"walk", 27, 116, 3072},
    {"door", 18, 58, 3072},       {"single", 27, 116, 3072}, {"rapid", 27, 116, 3072},
    {"salvo", 27, 116, 3072},     {"actor", 95, 13, 3072},   {"blasts", 27, 116, 3072},
    {"transition", 33, 123, 3816},
    {"wall", 27, 116, 0}, {"floor", 33, 123, 3072}, {"rocket", 27, 116, 3072},
    {"under",18,51,2048}, {"entry",34,116,3072}};

void animate(PlayLevel& level, PlaySession& session, Helmet& helmet, CameraPose& pose, int i,
             const std::string& action) {
    auto& world = level.assets.level;
    auto& shots = world.projectiles;
    if (action == "turn") pose.heading = (pose.heading + 23) & 4095;
    if (action == "walk") pose.y -= 2048;
    if (action == "under") pose.x -= 2048;
    if (action == "entry") pose.y -= 2048;
    if (action == "transition" && i % 10 == 0) {
        level.change_level((i / 10 + 1) % 12, &helmet);
        pose = world.start_pose();
    }
    if (action == "door") {
        if (!i) require(world.doors.use(50), "Door activation");
        world.doors.update(4, 18, 59);
    }
    if (action == "single" || action == "rocket" || action == "rapid" || action == "salvo" || action == "blasts" ||
        action == "actor") {
        shots.advance_clock(4);
        session.weapons.advance(4);
        shots.advance(world, 4, pose);
        if (action == "single" && !i) {
            session.weapons.advance(400);
            require(
                shots.fire(session.weapons, session.player, session.random, level.assets.camera, pose, {}),
                "Player attack");
        }
        if (action == "actor" && i % 24 == 0)
            require(shots.fire_actor(17, world.actor(17), level.assets.actors.projectile(7), pose),
                    "Actor attack");
        const auto launch = [&](unsigned type, int offset) {
            require(shots.fire_scripted({pose.x + offset, pose.y - 65536, pose.heading},
                                        level.assets.actors.projectile(type)),
                    "Launcher");
        };
        if (action == "rocket" && !i) launch(4,0);
        if (action == "rapid" && i % 6 == 0) launch(2, 0);
        if ((action == "salvo" || action == "blasts") && i % 24 == 0)
            for (int offset : {-12000, 0, 12000})
                launch(action == "salvo" ? 3 : 4, offset);
    }
}

void measure(const std::filesystem::path& directory, const Viewport& view, bool gpu, bool vdl, int count,
             unsigned index) {
    require(index < std::size(scenarios), "Invalid scenario");
    const auto& test = scenarios[index];
    const std::string action = test.name;
    Helmet helmet(directory, view);
    std::optional<MetalFrames> metal;
    if (gpu) metal.emplace(helmet);
    PlaySession session(directory);
    const auto load = SDL_GetTicksNS();
    PlayLevel level(directory, test.level, {}, 0, 1, session, helmet.shared_bank());
    auto& hud = woe_test::attach_hud(level, session, helmet.resources());
    hud.state.shades = &level.assets.shade_tables;
    auto& scene = level.scene;
    scene.configure(view);
    level.set_dynamic_lighting(vdl);
    const auto loaded = SDL_GetTicksNS();
    if (metal) {
        require_sdl(metal->world.resize(view.width(), view.height()));
        scene.initialize_gpu(metal->device.get());
    }
    const auto drain = [&] {
        if (metal) require_sdl(SDL_WaitForGPUIdle(metal->device.get()));
    };
    CameraPose pose{test.x * 65536 + 32768, test.y * 65536 + 32768, test.heading};
    constexpr auto shade = Shading::original_static;
    std::vector<std::uint32_t> pixels;
    std::vector<double> samples;
    samples.reserve(count);
    double prepare = 0, render = 0, lighting = 0, first = 0;
    Uint64 begin = 0;
    std::size_t active = 0, rays = 0, misses = 0, ranges = 0;
    std::uint64_t previous = 0, publication = 0;
    for (int i = -30; i < count; ++i) {
        if (!i) {
            drain();
            if (const auto* field=scene.lighting_scene()) {
                previous=field->updates();
                publication=field->radiance().revision;
            }
            begin = SDL_GetTicksNS();
        }
        const auto start = SDL_GetTicksNS();
        if (i >= 0 && index) animate(level, session, helmet, pose, i, action);
        SceneTiming time;
        if (metal)
            scene.render_gpu(metal->world.colorTarget(), pose, shade, nullptr, 0, &time);
        else
            scene.render_into(pixels, pose, shade, 0, &time);
        hud.state.weaponGain = scene.weapon_gain();
        helmet.update(level.assets.level, pose, level.assets.camera.direction(pose.heading), 0, i + 30,
                      hud.state);
        if (metal)
            metal->draw_overlay(helmet);
        else
            helmet.compose(pixels);
        const auto end = SDL_GetTicksNS();
        if (i>=0 && std::getenv("WOE_LIGHTING_DUMP")) {
            if (metal) {
                scene.render_into(pixels, pose, shade, 0);
                metal->compare(metal->screen.colorTarget(),helmet.width(), helmet.height(), helmet.compose(pixels));
            }
            const auto file=std::string(std::getenv("WOE_LIGHTING_DUMP"))+"-"+std::to_string(i)+".rgb";
            std::ofstream out(file,std::ios::binary);
            out << view.width()<<" "<<view.height()<<"\n";
            out.write(reinterpret_cast<const char*>(pixels.data()), pixels.size()*4);
        }
        if (i == -30) first = time.lightingMs;
        if (i < 0) continue;
        if (const auto* field = scene.lighting_scene()) {
            if (action=="transition" && i%10==0) previous=publication=0;
            if (field->radiance().revision!=publication) {
                publication=field->radiance().revision;
                ranges += field->radiance().changes.size();
            }
            active = std::max(active, field->lights().size());
            if (previous != field->updates()) {
                previous = field->updates();
                rays += field->statistics().rays;
                misses += field->statistics().misses;
            }
        }
        samples.push_back((end - start) * 1e-6);
        prepare += time.prepareMs;
        render += time.renderMs;
        lighting += time.lightingMs;
    }
    const auto submitted = SDL_GetTicksNS();
    drain();
    const auto completed = SDL_GetTicksNS();
    const auto memory = peak_memory();
    const double mean = (completed - begin) * 1e-6 / count;
    std::sort(samples.begin(), samples.end());
    const auto* lights = scene.lighting_scene();
    require(index || !vdl || (lights && lights->updates() == 1), "Stationary frame invalidated light cache");
    if (metal) {
        scene.render_into(pixels, pose, shade, 0);
        metal->compare(metal->screen.colorTarget(), helmet.width(), helmet.height(), helmet.compose(pixels));
    }
    std::cout << (gpu ? SDL_GetGPUDeviceDriver(metal->device.get()) : "cpu") << ','
              << (vdl ? "vortex" : "original") << ',' << helmet.width() << 'x' << helmet.height() << ','
              << view.width() << 'x' << view.height() << ',' << count << ',' << prepare / count << ','
              << render / count << ',' << lighting / count << ',' << mean << ',' << 1000 / mean << ','
              << samples[std::size_t(std::ceil(count * .95)) - 1] << ','
              << samples[std::size_t(std::ceil(count * .99)) - 1] << ',' << (completed - submitted) * 1e-6
              << ',' << memory << ',' << (loaded - load) * 1e-6 << ',' << first << ','
              << (lights ? lights->lights().size() : 0) << ',' << (lights ? lights->updates() : 0) << ','
              << (lights ? lights->statistics().bytes : 0) << ',' << samples[count / 2] << ','
              << samples.back() << ',' << action << ',' << active << ',' << rays << ',' << misses
              << ',' << (lights ? lights->receivers().size() : 0) << ',' << ranges
              << ',' << (lights ? lights->radiance().words.size() : 0) << '\n';
}
}
int main(int argc, char** argv) try {
    require(argc == 7 || argc == 8, "lighting_benchmark ORIGINAL cpu|gpu original|vortex WIDTH HEIGHT FRAMES "
                                    "[SCENARIO 0..20] (0 0 = desktop)");
    const std::string backend = argv[2], mode = argv[3];
    const int count = std::stoi(argv[6]);
    require((backend == "cpu" || backend == "gpu") && (mode == "original" || mode == "vortex") && count > 0,
            "Invalid run");
    TestVideo video(true);
    measure(std::filesystem::u8path(argv[1]), projection(std::stoi(argv[4]), std::stoi(argv[5])),
            backend == "gpu", mode == "vortex", count, argc == 8 ? std::stoul(argv[7]) : 0);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
