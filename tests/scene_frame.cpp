#include "game/viewport.h"
#include "integration/scene_frame.h"

#include <algorithm>

int main()
{
    static_assert(woe::scene_width == 256 && woe::scene_height == 164);
    const auto frame = woe::make_scene_frame();
    return frame.size() == 256 * 164 &&
           std::all_of(frame.begin(), frame.end(), [](auto pixel) { return pixel == 0x000000ffu; })
           ? 0 : 1;
}
