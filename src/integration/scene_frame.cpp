#include "integration/scene_frame.h"
#include "game/viewport.h"

#include <vortex/core/graphics/color.h>
#include <vortex/render/first_person/scene_renderer.h>

std::vector<std::uint32_t> woe::make_scene_frame()
{
    std::vector<std::uint32_t> pixels(scene_width * scene_height);
    constexpr auto black = vortex::packOpaqueRgb(0, 0, 0);
    vortex::first_person::fillBackground(pixels, scene_width, scene_height, black, black);
    return pixels;
}
