#include "app/launch.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "render/lighting/scene.h"
#include "resources/game_random.h"

#include <providers.h>
#include <vortex/world/level_validation.h>
#include <vortex/world/lighting_profile.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
namespace w = vortex::world;
using namespace woe;
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void inspect(const w::LevelSource& source, const std::filesystem::path& directory) {
    for (unsigned i = 0; i < source.count(); ++i) {
        const auto level = w::inspect(source, i);
        const auto& rig = level.lighting.value();
        require(!rig.lights.empty() && rig.lights.size() == rig.labels.size(), "Missing fixture metadata");
        require(rig.environment.cells.size() == 128 * 128, "Missing environment");
        auto assets = LevelAssets::load(directory, i);
        assets.level.initialize_script(assets.level.start_pose());
        LevelRenderer renderer(assets, 2);
        renderer.set_dynamic_lighting(true);
        renderer.render();
        const auto& lights = renderer.lighting_scene()->lights();
        std::cout << i << " provider=" << rig.lights.size() << " runtime=" << lights.size() << '\n';
        require(lights.size() == rig.lights.size(), "Provider and gameplay disagree on fixture count");
        for (std::size_t n = 0; n < lights.size(); ++n) {
            const auto& lamp = rig.lights[n];
            require(lamp.id == lights[n].id && lamp.key() == lights[n].key() &&
                        lamp.color == lights[n].color && lamp.intensity == lights[n].intensity,
                    "Provider and gameplay disagree on lighting");
        }
    }
}

void playback(const w::LevelSource& source, const std::filesystem::path& directory,
              const std::filesystem::path& path) {
    require(!std::filesystem::exists(path), "Refusing to overwrite an existing profile");
    auto assets = LevelAssets::load(directory);
    const auto level = w::inspect(source, 0);
    const auto& base = level.lighting.value();
    auto edited = base;
    edited.lights.at(0).color = {1, 0, 1};
    edited.lights.at(0).radius = 3.2;
    edited.lights.at(1).enabled = false;
    edited.controls.sky = {.4f, .4f, .7f};
    const auto pose = assets.level.start_pose();
    auto& added = edited.lights.emplace_back();
    added.id = 1ULL << 59;
    added.position = {pose.x / 65536., pose.y / 65536., .5};
    added.color = {1, 0, 0};
    added.radius = 3;
    added.intensity = 2;
    added.lifetime = .15;
    w::writeLightingProfile(path, base, edited);
    LevelRenderer first(assets, 2);
    const auto original = first.render().pixels;
    first.set_dynamic_lighting(true);
    const auto expected = first.render().pixels;
    const auto gain = first.weapon_gain();
    assets.lightingProfile = path;
    LevelRenderer second(assets, 2);
    require(original == second.render().pixels && !second.lighting_scene(), "Profile modified Original");
    second.set_dynamic_lighting(true);
    const auto altered = second.render().pixels;
    require(expected != altered && second.weapon_gain() != gain, "Missing profile contribution");
    const auto& lights = second.lighting_scene()->lights();
    require(lights.size() == edited.lights.size() && lights.back().id == added.id &&
                lights[0].color == edited.lights[0].color && lights[0].radius == 3.2 && !lights[1].enabled,
            "Incomplete profile");
    require(second.lighting_scene()->environment().sky == edited.controls.sky, "Missing sky");
    second.set_dynamic_lighting(false);
    require(original == second.render().pixels, "Profile leaked into Original");
    second.set_dynamic_lighting(true);
    require(altered == second.render().pixels, "Profile not restored");
    edited.lights.pop_back();
    w::writeLightingProfile(path, base, edited);
    LevelRenderer control(assets, 2);
    control.set_dynamic_lighting(true);
    const auto steady = control.render().pixels;
    require(steady != altered && control.weapon_gain() != second.weapon_gain(),
            "Added source missing in temporal fixture");
    assets.level.projectiles.advance_clock(256);
    require(second.render().pixels == steady && second.weapon_gain() == control.weapon_gain(),
            "Free source did not expire");
    const auto expired = second.lighting_scene()->updates();
    assets.level.projectiles.advance_clock(256);
    second.render();
    require(second.lighting_scene()->updates() == expired, "Expired override invalidated the field");
    auto painted = base;
    const auto floor = assets.level.attribute(pose.x >> 16, pose.y >> 16, 1);
    const auto material = vdl::wall_bindings(assets).at(floor) - 2;
    painted.materials.at(material).self = {0, 1, 1};
    w::writeLightingProfile(path, base, painted);
    LevelRenderer third(assets, 2);
    third.set_dynamic_lighting(true);
    require(third.render().pixels != expected, "No floor material response");
    const auto checkFallback = [&] {
        LevelRenderer fallback(assets, 2);
        fallback.set_dynamic_lighting(true);
        require(expected == fallback.render().pixels, "Profile fallback");
    };
    auto wrong = base;
    wrong.identity.level = "1";
    w::writeLightingProfile(path, wrong, wrong);
    checkFallback();
    std::ofstream(path) << "invalid profile";
    checkFallback();
    std::filesystem::remove(path);
    checkFallback();

    // Load the same edits after the world has already advanced. A colour
    // change must not pin the fire animation at its original intensity.
    GameRandom random(directory / "WOE.RSC");
    assets.level.accrue_animation_ticks(Level::animation_interval);
    require(assets.level.sample_animations(pose, &random), "Missed animation cycle");
    first.render();
    const auto& live = first.lighting_scene()->lights();
    auto animated = base;
    std::size_t changed = 0;
    for (std::size_t i = 0; i < live.size(); ++i) {
        if (base.lights.at(i).intensity == live[i].intensity) continue;
        animated.lights.at(i).color = {1, 0, 0};
        ++changed;
    }
    require(changed > 0, "No fixture advanced");
    w::writeLightingProfile(path, base, animated);
    LevelRenderer resumed(assets, 2);
    resumed.set_dynamic_lighting(true);
    resumed.render();
    const auto& after = resumed.lighting_scene()->lights();
    require(after.size() == live.size(), "Animation changed light count");
    for (std::size_t i = 0; i < live.size(); ++i)
        require(after[i].intensity == live[i].intensity && after[i].color == animated.lights[i].color,
                "Colour edit changed the frame's energy");
    std::filesystem::remove(path);
}

void arguments() {
    char app[] = "woe", flag[] = "--lighting-profile", file[] = "test.vlight";
    char* args[] = {app, flag, file};
    const auto options = parse_arguments(3, args);
    require(options.lightingProfile == file && !options.dynamicLighting, "Profile implies a mode change");
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    const auto directory = std::filesystem::u8path(argv[1]);
    const auto source = providers[0].open(directory);
    arguments();
    playback(*source, directory, "profile-roundtrip.vlight");
    inspect(*source, directory);
}
