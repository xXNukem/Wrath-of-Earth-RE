#pragma once

#include "game/viewport.h"
#include <array>
#include <vector>
#include <cstdint>

namespace woe {
class Level;
class RscArchive;

struct CameraPose {
    std::uint32_t x, y; // Raw 16.16 cell coordinates.
    std::uint16_t heading;
};

struct ColumnRay {
    std::uint16_t heading;
    std::int32_t dx, dy; // 16.16 components in the normal driver's camera basis.
};

CameraPose initial_camera_pose(const Level& level);

class CameraProjection {
public:
    static CameraProjection load(RscArchive& archive);
    ColumnRay direction(std::uint16_t heading) const;
    std::vector<ColumnRay> rays(const CameraPose& pose, Viewport view=Viewport{}) const;

private:
    CameraProjection() = default;
    std::array<std::int32_t, 1024> quarter_turn_{};
    std::array<int, scene_width> offsets_{};
};
}
