#pragma once
#include "app/play_input.h"
#include "integration/play_trial.h"
#include "render/helmet.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include <SDL3/SDL_timer.h>
#include <vortex/core/graphics/overlay_frame.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

namespace woe {
struct PlayLevel {
    LevelAssets assets;
    LevelRenderer scene;
    PlaySimulation simulation;
    std::optional<HudSession> hud;
    vortex::OverlayFrame frame;

    PlayLevel(const std::filesystem::path& directory, unsigned number, std::optional<CameraPose> start,
              unsigned threads, int scale, PlaySession& session, std::shared_ptr<const HudBank> bank = {},
              const vortex::world::Trial* trial=nullptr)
        : assets([&]{
              auto loaded=LevelAssets::load(directory,number,session.scenario,std::move(bank),session.lighting);
              if (trial) start=apply_trial(loaded,*trial);
              return loaded;
          }()), scene(assets, threads, scale),
          simulation(start.value_or(assets.level.start_pose()), assets.level, assets.camera, session, assets.items,assets.actors) {
        simulation.refreshTargets = [this, &session] {
            const auto shading = session.player.infrared_active() ? Shading::infrared : Shading::original_static;
            scene.prepare_targets(simulation.pose(), shading, simulation.item_animation_ticks());
            return scene.use_targets(true);
        };
        simulation.sonarVisibility=[this](CameraPose p)->const SonarCells& { return scene.sonar_visibility(p); };
    }

    // Keep borrowed Level, camera and sonar addresses stable for the whole game.
    PlayLevel(const PlayLevel&)=delete;
    PlayLevel& operator=(const PlayLevel&)=delete;
    void set_dynamic_lighting(bool enabled) {
        scene.set_dynamic_lighting(enabled);
        assets.level.projectiles.capture_flashes(enabled);
    }
    void change_level(unsigned number, Helmet* helmet, std::optional<std::uint64_t> now = {}) {
        auto next=assets.prepare_level(number);
        next.level.projectiles.capture_flashes(assets.level.projectiles.capturing());
        scene.prepare_level(next);
        assets.install(std::move(next));
        frame={};
        if (helmet) helmet->reset();
        simulation.enter_level(now ? *now : SDL_GetTicksNS());
    }
};
}
