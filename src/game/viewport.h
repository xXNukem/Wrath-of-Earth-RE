#pragma once

#include <stdexcept>

namespace woe {
inline constexpr int scene_width = 256;
inline constexpr int scene_height = 164;
struct Viewport {
    explicit Viewport(int factor=1) : scale(factor) {
        if (scale<1 || scale>5) throw std::invalid_argument("Scale must be in [1,5]");
    }
    int width() const { return scene_width*scale; }
    int height() const { return scene_height*scale; }
    int horizon() const { return height()/2; }
    const int scale;
};
}
