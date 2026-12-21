#pragma once

#include "world/camera_pose.h"
#include "geometry/viewport.h"
#include "render/frame.h"
#include "player/sonar.h"
#include "render/hud_state.h"
#include "world/level_script.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace woe {
namespace vdl {
class Scene;
struct Diagnostics;
}
struct LevelAssets;
struct LevelContents;
struct SpriteBatch;
enum class LevelObjects { all, sprites_only };

struct SightCandidate;
// Durations on the calling thread, including waits. On GPU renderMs
// includes plane preparation and command submission, not device execution.
// lightingMs is the optional scene lighting update within prepareMs.
struct SceneTiming {
    double prepareMs{}, renderMs{}, targetsMs{}, lightingMs{};
};

class LevelRenderer {
public:
    // The caller keeps assets alive for the lifetime of the renderer.
    LevelRenderer(const LevelAssets& assets, unsigned threads, int scale=1);
    LevelRenderer(const LevelAssets&&, unsigned, int = 1) = delete;
    ~LevelRenderer();
    unsigned threads() const;
    void configure(Viewport);
    void set_dynamic_lighting(bool enabled);
    const vdl::Scene* lighting_scene() const;
    void inspect_lighting(const vdl::Diagnostics&);
    std::uint32_t weapon_gain() const;
    void prepare_level(const LevelContents& next);
    std::optional<HudContact> hud_contact() const;
    const SonarCells& sonar_visibility(CameraPose);
    const std::vector<SightCandidate>& sight_candidates() const;
    UseTargets use_targets(bool visibleOnly = false) const;
    std::optional<std::size_t> door_target() const;
#ifdef WOE_GPU
    void initialize_gpu(SDL_GPUDevice* device);
    // queries preserves the simulation pose when the expanded view interpolates.
    void render_gpu(SDL_GPUTexture* target,std::optional<CameraPose> view = std::nullopt,
                    Shading shading = Shading::original_static, const SpriteBatch* sprites = nullptr, std::uint64_t ticks = 0,
                    SceneTiming* timing = nullptr, std::optional<CameraPose> queries = {});
#endif
    // Rebuild query results for a saved presentation without rasterization.
    void prepare_targets(CameraPose, Shading, std::uint64_t ticks);
    void render_into(std::vector<std::uint32_t>& pixels,CameraPose view,Shading shading,std::uint64_t ticks,
                     SceneTiming* timing = nullptr, std::optional<CameraPose> queries = {});
    WallFrame render(std::optional<CameraPose> view = std::nullopt, Shading shading = Shading::original_static,
                     const SpriteBatch* sprites = nullptr, LevelObjects objects = LevelObjects::all, std::uint64_t ticks = 0);

private:
    struct State;
    std::unique_ptr<State> state_;
};

WallFrame render_level_zero(const std::filesystem::path& directory, unsigned threads,
                            std::optional<CameraPose> view = std::nullopt, Shading shading = Shading::original_static);
}
