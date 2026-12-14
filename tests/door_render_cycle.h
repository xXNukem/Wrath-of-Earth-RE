#pragma once

#include "render/level_assets.h"
#include "render/level_renderer.h"

#include <cstddef>
#include <stdexcept>

namespace door_test {
inline constexpr woe::CameraPose vertical{0x128000, 0x378000, 0x400};
inline constexpr woe::CameraPose lateral{0x128000, 0x418000, 0xc00};

// The camera stays fixed for readback. The distant player cell triggers closing.
template<class Draw>
void cycle(woe::LevelAssets& assets, woe::LevelRenderer& scene, woe::CameraPose pose,
           std::size_t leaf, Draw draw) {
    for (int step = 0; step <= 16; ++step) {
        const int phase = step <= 8 ? step : 16 - step;
        draw(pose, phase);
        if (step == 0) {
            if (scene.door_target() != leaf || !assets.level.doors.use(leaf))
                throw std::runtime_error("Door cycle failed to activate the centered leaf");
        } else if (step < 16) {
            assets.level.doors.update(30, 0, 0);
        }
    }
}
}
