#pragma once

#include "game/camera.h"
#include <filesystem>
#include <optional>
#include <memory>
#include <vector>
#include <cstdint>
#include <vortex/render/first_person/raycast/grid_traversal.h>

struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace woe {
class Level;
struct SpriteBatch;

// Source displacement from the texture midpoint, for a visible outward row.
int wall_row_offset(int half_height, int row, int scale=1);
int primary_wall_slot(const Level& level, int kind, unsigned appearance, unsigned face);

struct WallHit {
    int x, y, kind, slot, column, depth, scale;
    unsigned face;
    std::uint8_t shade_attribute;
};

struct WallFrame {
    std::vector<std::uint32_t> pixels;
    std::vector<WallHit> hits;
    std::vector<std::uint8_t> ceiling_zero; // Visible upper-half samples for IM-009.
};

struct WallContact {
    double distance, u;
    unsigned face;
};

std::optional<WallContact> primary_contact(int kind, const vortex::GridRay& ray,
                                          const vortex::RayCellInterval& cell);
enum class Shading { original_static, unshaded };

class LevelRenderer {
public:
    LevelRenderer(const std::filesystem::path& directory, unsigned threads, int scale=1);
    ~LevelRenderer();
    const Level& level() const;
    const CameraProjection& projection() const;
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
