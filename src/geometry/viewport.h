#pragma once

#include <stdexcept>

namespace woe {
inline constexpr int scene_width = 256;
inline constexpr int scene_height = 164;
// N_NORM projects a half-height of 91 pixels at a depth of one 16.16 cell.
inline constexpr int scene_focal_pixels = 176;
inline constexpr int scene_size_numerator = 0x5b0000;
inline constexpr int scene_near_depth = 0x54b6;

struct Viewport {
    static constexpr int max_scale = 5;

    explicit Viewport(int factor=1) : scale(factor) {
        if (scale < 1 || scale > max_scale) throw std::invalid_argument("Scale must be in [1,5]");
    }
    int width() const { return scene_width*scale; }
    int height() const { return scene_height*scale; }
    int horizon() const { return height()/2; }
    const int scale;
};
}
