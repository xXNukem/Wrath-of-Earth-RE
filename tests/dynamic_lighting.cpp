#include "app/launch.h"
#include "app/test_poses.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "render/lighting/scene.h"
#include "resources/combat_lighting.h"
#include "resources/game_random.h"
#include "test_check.h"
#include "test_video.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#include "render/helmet.h"
#endif

#include <vortex/world/trial.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;

void options() {
    char app[] = "woe", flag[] = "--lighting", original[] = "original", vortex[] = "vortex", bad[] = "off";
    char* args[]{app, flag, original, flag, vortex};
    require(!parse_arguments(1, args).dynamicLighting, "Unexpected override");
    require(parse_arguments(3, args).dynamicLighting == false, "Original option");
    require(parse_arguments(5, args).dynamicLighting == true, "Vortex option");
    args[2] = bad;
    woe_test::expect_rejection<std::invalid_argument>([&] { parse_arguments(3, args); }, "Bad lighting");
}

void opening(LevelAssets& assets, LevelRenderer& renderer) {
    auto& doors = assets.level.doors;
    const auto* scene = renderer.lighting_scene();
    const auto through = [&](double z) {
        return scene->visible({18.6, 56.15, z}, {18.6, 56.85, z});
    };
    require(scene->visible({33.5, 123.5, .5}, {33.5, 123.5, 1.15}), "Sky blocked upper band");
    require(!scene->visible({27.5, 116.5, .5}, {27.5, 116.5, 1.15}), "Solid ceiling transmitted");
    require(!through(.5), "Closed 50 transmitted");
    const auto& leaves = scene->moving_receivers();
    require(!leaves.empty() && leaves.size()%2==0,"Missing panel faces");
    for (std::size_t i=0;i<leaves.size();i+=2) {
        const auto& a=leaves[i].corners;
        const auto& b=leaves[i+1].corners;
        require(a[0].u==1 && a[1].u==0 && b[0].u==0 && b[1].u==1 &&
                a[0].position.x==b[1].position.x && a[0].position.y==b[1].position.y,
                "Panel mask must address B to A on both sides");
    }
    require(doors.use(50), "Opening 50");
    for (unsigned step = 0; step < 16; ++step) {
        doors.update(30, 18, 59);
        const auto start = std::chrono::steady_clock::now();
        renderer.render();
        const auto elapsed =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start);
        const auto pose = doors.pose(50).value();
        std::cout << "door " << pose.travel << " ms " << elapsed.count() << " hits "
                  << scene->statistics().hits << " rays " << scene->statistics().rays << '\n';
        require(through(.5) == (pose.travel > 0), "Door centre");
        if (pose.travel == 16) require(!through(.1), "Door lower half");
        if (pose.travel == 32) require(through(.1), "Open leaf");
    }
    require(!through(.5), "Closure did not restore shadow");
}

void materials(LevelAssets& assets, LevelRenderer& renderer) {
    const auto& level = assets.level;
    const auto* scene = renderer.lighting_scene();
    const auto find = [&] {
        return std::find_if(scene->sources().begin(), scene->sources().end(), [](const auto& source) {
            return std::string_view(source.family) == "Ceiling" && source.resource == 120;
        });
    };
    require(find() != scene->sources().end(), "Absent fluorescent");
    const auto cell = find()->instance;
    const auto slot = level.attribute(cell % 128, cell / 128, 2);
    const auto before = scene->lights().size();
    vortex::world::Trial trial;
    trial.changes.push_back({vortex::world::Change::cell, cell, 2, {0}});
    assets.level.apply_trial(trial);
    renderer.render();
    require(scene->lights().size() + 1 == before, "Removed material still emitted");
    trial.changes.front().values[0] = slot;
    assets.level.apply_trial(trial);
    renderer.render();
    require(scene->lights().size() == before, "Restored material absent");
}

CameraPose review_pose(unsigned level) {
    // At least one lit receiver in every scene, including the two alien facilities.
    struct Position {
        unsigned x, y, heading;
    };
    constexpr std::array<Position, 12> views{{{86, 35, 2048},
                                              {73, 66, 2048},
                                              {98, 115, 2048},
                                              {9, 119, 1902},
                                              {102, 10, 2048},
                                              {69, 95, 2143},
                                              {71, 94, 2679},
                                              {61, 103, 0},
                                              {24, 90, 3072},
                                              {59, 17, 2048},
                                              {110, 21, 2194},
                                              {64, 89, 2926}}};
    const auto& p = views.at(level);
    return {p.x * 65536 + 32768, p.y * 65536 + 32768, std::uint16_t(p.heading)};
}

void exposure(LevelAssets& assets, LevelRenderer& renderer, CameraPose pose) {
    const std::uint8_t dark = 0;
    vortex::world::Trial trial;
    trial.exposure.publish({1, 1, 1, 128}, &dark, std::array<vortex::LightEmitter, 0>{});
    assets.level.apply_trial(trial);
    renderer.set_dynamic_lighting(false);
    const auto reference = renderer.render(pose).pixels;
    renderer.set_dynamic_lighting(true);
    require(renderer.render(pose).pixels == reference, "Trial exposure mixed with VDL");
    assets.level.apply_trial({});
}

void lamp_program(const std::filesystem::path& root, LevelAssets& assets, LevelRenderer& renderer) {
    auto lighting = std::make_shared<CombatLighting>(root);
    assets.level.bind_lighting(lighting);
    GameRandom random(root / "WOE.RSC");
    const auto* scene = renderer.lighting_scene();
    const auto lamp = [&] {
        const auto& lights = scene->lights();
        const auto it = std::find_if(lights.begin(), lights.end(), [](const auto& light) {
            return light.position.x == 72.5 && light.position.y == 5.5;
        });
        require(it != lights.end(), "Missing Outer Settlement lamp");
        return it->intensity;
    };
    require(assets.level.attribute(72, 5, 0) == 42, "Unexpected lamp selector");
    double low = 0, high = 0;
    for (unsigned phase = 0; phase < 4; ++phase) {
        lighting->advance(33, random);
        renderer.render();
        const auto power = lamp();
        std::cout << "lamp selector " << unsigned(lighting->selector(42)) << " power " << power << '\n';
        if (lighting->selector(42) == 16) high = power;
        if (lighting->selector(42) == 20) low = power;
    }
    require(high > low && low > 0, "Program 42 failed to modulate the standing lamp");
}

void inventory(const std::filesystem::path& root, bool gpu) {
#ifdef WOE_GPU
    std::optional<MetalFrames> metal;
    if (gpu) metal.emplace(Helmet(root, Viewport(5)));
#else
    (void)gpu;
#endif
    auto assets = LevelAssets::load(root);
    LevelRenderer renderer(assets, 4);
    GameRandom random(root / "WOE.RSC");
    const auto field = test_poses("field").front();
    const auto original = renderer.render(field).pixels;
    require(!renderer.lighting_scene(), "Original prepared VDL");
    const auto thermal = renderer.render(field, Shading::infrared).pixels;
    renderer.set_dynamic_lighting(true);
    for (unsigned n = 0; n < LevelData::level_count; ++n) {
        if (n) {
            auto next = assets.prepare_level(n);
            renderer.prepare_level(next);
            assets.install(std::move(next));
            require(!renderer.lighting_scene(), "Previous scene retained");
        }
        const auto before = random.position();
        const auto pixels = renderer.render().pixels;
        const auto* scene = renderer.lighting_scene();
        require(scene && scene->statistics().rays && scene->lights().size() == scene->sources().size(),
                "No spatial field");
        std::set<std::uint64_t> ids;
        for (const auto& light : scene->lights())
            require(light.valid() && ids.insert(light.id).second && (light.id >> 48) == n + 1,
                    "Emitter identity");
        auto turned = assets.level.start_pose();
        turned.heading ^= 2048;
        renderer.render(turned);
        require(scene->updates() == 1 && scene->lights().size() == ids.size(),
                "View invalidated light cache");
        require(random.position() == before, "View consumed RNG");
#ifdef WOE_GPU
        if (metal) {
            metal->render_backdrop(renderer, Viewport{}, assets.level.start_pose());
            metal->compare(metal->world.colorTarget(), scene_width, scene_height, pixels);
        }
#endif
        const auto close = review_pose(n);
        const auto enhanced = renderer.render(close).pixels;
        renderer.set_dynamic_lighting(false);
        require(enhanced != renderer.render(close).pixels, "Unlit review camera");
        renderer.set_dynamic_lighting(true);
#ifdef WOE_GPU
        if (metal) {
            renderer.render_gpu(metal->world.colorTarget(), close);
            metal->compare(metal->world.colorTarget(), scene_width, scene_height, enhanced);
        }
#endif
        if (n == 4) lamp_program(root, assets, renderer);
        if (n) continue;
        const auto lit = renderer.render(field).pixels;
        require(lit != original, "No illumination on arc");
        require(renderer.render(field, Shading::infrared).pixels == thermal, "Infrared changed");
        for (int i = 0; i < 4; ++i) {
            renderer.set_dynamic_lighting(false);
            require(renderer.render(field).pixels == original, "Original changed");
            renderer.set_dynamic_lighting(true);
            require(renderer.render(field).pixels == lit, "Toggle drift");
        }
        for (const auto& view : {Viewport(2), Viewport::expanded(960, 540, 2, 100, false)}) {
            renderer.configure(view);
            const auto frame = renderer.render(field).pixels;
            require(scene->updates() == 1 && frame.size() == std::size_t(view.width()) * view.height(),
                    "FOV invalidation");
#ifdef WOE_GPU
            if (metal) {
                metal->render_backdrop(renderer, view, field);
                metal->compare(metal->world.colorTarget(), view.width(), view.height(), frame);
                renderer.initialize_gpu(nullptr);
            }
#endif
        }
        renderer.configure(Viewport{});
        materials(assets, renderer);
        opening(assets, renderer);
        const auto old = scene->lights();
        for (int i = 0; i < 4; ++i) {
            assets.level.accrue_animation_ticks(61);
            assets.level.sample_animations(turned, &random);
            renderer.render(turned);
        }
        require(std::equal(old.begin(), old.end(), scene->lights().begin(), scene->lights().end(),
                           [](const auto& a, const auto& b) { return a.id == b.id; }),
                "Unstable frame identity");
        require(!std::equal(old.begin(), old.end(), scene->lights().begin(),
                            [](const auto& a, const auto& b) { return a.intensity == b.intensity; }),
                "Animation energy frozen");
        exposure(assets, renderer, field);
        assets.level.initialize_script(assets.level.start_pose());
        renderer.render(field);
        const auto initially = scene->sources();
        bool changed = false;
        for (int step = 0; step < 12 && !changed; ++step) {
            assets.level.update_periodic(64, assets.level.start_pose());
            renderer.render(field);
            changed = !std::equal(initially.begin(), initially.end(), scene->sources().begin(),
                                  scene->sources().end(),
                                  [](const auto& a, const auto& b) { return a.resource == b.resource; });
        }
        require(changed, "Scripted panel sequence did not advance");
        vdl::Diagnostics options;
        options.fixtures = options.ambient = options.sky = false;
        options.testSource = true;
        renderer.inspect_lighting(options);
        const auto test = renderer.render(field).pixels;
        require(scene->lights().size() == 1 && renderer.weapon_gain() != 0, "Test source missing");
#ifdef WOE_GPU
        if (metal) {
            metal->render_backdrop(renderer, Viewport{}, field);
            metal->compare(metal->world.colorTarget(), scene_width, scene_height, test);
            renderer.set_dynamic_lighting(false);
            const auto base = renderer.render(field).pixels;
            renderer.render_gpu(metal->world.colorTarget(), field);
            metal->compare(metal->world.colorTarget(), scene_width, scene_height, base);
            const auto ir = renderer.render(field, Shading::infrared).pixels;
            renderer.set_dynamic_lighting(true);
            renderer.render_gpu(metal->world.colorTarget(), field, Shading::infrared);
            metal->compare(metal->world.colorTarget(), scene_width, scene_height, ir);
            require(!renderer.weapon_gain(), "IR weapon gain");
            renderer.initialize_gpu(nullptr);
        }
#endif
        assets.level.accrue_animation_ticks(61);
        assets.level.sample_animations(turned, &random);
        renderer.render(turned);
        require(scene->lights().size() == 1, "Disabled fixture reappeared");
    }
}
}
int main(int argc, char** argv) try {
    require(argc == 2 || argc == 3, "Expected original directory and optional GPU");
    options();
    TestVideo video(argc == 3);
    inventory(std::filesystem::u8path(argv[1]), argc == 3);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
