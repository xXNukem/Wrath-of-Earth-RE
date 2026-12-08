#pragma once

#include "geometry/camera.h"
#include "render/frame.h"
#include <filesystem>
#include <optional>
#include <memory>

struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace woe {
struct LevelAssets;
struct SpriteBatch;

class LevelRenderer {
public:
    // The caller keeps assets alive for the lifetime of the renderer.
    LevelRenderer(const LevelAssets& assets, unsigned threads, int scale=1);
    LevelRenderer(const LevelAssets&&, unsigned, int = 1) = delete;
    ~LevelRenderer();
#ifdef WOE_GPU
    void initialize_gpu(SDL_GPUDevice* device);
    void render_gpu(SDL_GPUTexture* target,std::optional<CameraPose> view = std::nullopt,
                    Shading shading = Shading::original_static, const SpriteBatch* sprites = nullptr);
#endif
    WallFrame render(std::optional<CameraPose> view = std::nullopt, Shading shading = Shading::original_static,
                     const SpriteBatch* sprites = nullptr);

private:
    struct State;
    std::unique_ptr<State> state_;
};

WallFrame render_level_zero(const std::filesystem::path& directory, unsigned threads,
                            std::optional<CameraPose> view = std::nullopt, Shading shading = Shading::original_static);
}
