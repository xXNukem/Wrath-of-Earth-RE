#pragma once

#include <memory>
#include <stdexcept>
#include <vector>

namespace woe {
inline constexpr int scene_width = 256;
inline constexpr int scene_height = 164;
// N_NORM projects a half-height of 91 pixels at a depth of one 16.16 cell.
inline constexpr int scene_focal_pixels = 176;
inline constexpr int scene_size_numerator = 0x5b0000;
inline constexpr int scene_near_depth = 0x54b6;

struct ViewTables {
    std::vector<int> offsets, distances, skyColumns, skyRows;
};

struct Viewport {
    static constexpr int max_scale = 5;
    explicit Viewport(int factor=1) : scale(factor) {
        if (scale < 1 || scale > max_scale) throw std::invalid_argument("Scale must be in [1,5]");
    }
    static Viewport expanded(int width,int height,int scale,int fov,bool frame);
    int width() const { return columns*scale; }
    int height() const { return rows*scale; }
    int horizon() const { return height()/2; }
    double magnification() const { return double(focal)*240/(canvasRows*scene_focal_pixels); }

    int scale;
    int columns=scene_width, rows=scene_height, canvasRows=240;
    int focal=scene_focal_pixels, numerator=scene_size_numerator;
    bool helmetFrame=true;
    std::shared_ptr<const ViewTables> tables;
};
}
