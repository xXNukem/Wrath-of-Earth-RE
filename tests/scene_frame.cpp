#include "geometry/viewport.h"
#include <vortex/render/first_person/scene_renderer.h>

#include <algorithm>
#include <cstdint>
#include <vector>

int main()
{
    static_assert(woe::scene_width == 256 && woe::scene_height == 164);
    std::vector<std::uint32_t> frame(woe::scene_width*woe::scene_height);
    vortex::first_person::fillBackground(frame,woe::scene_width,woe::scene_height,0xff,0xff);
    return frame.size() == 256 * 164 &&
           std::all_of(frame.begin(), frame.end(), [](auto pixel) { return pixel == 0x000000ffu; })
           ? 0 : 1;
}
