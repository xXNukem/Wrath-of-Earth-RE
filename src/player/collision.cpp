#include "player/collision.h"
#include "world/level.h"
#include "geometry/camera.h"
#include <algorithm>

namespace woe {
namespace {
constexpr int footprint = 0x6400;

bool passable(const Level& level, bool alongY, std::int64_t edge,
              std::int64_t side, int span) {
    constexpr int extent = 128 << 16;
    if (edge < 0 || side < 0 || edge >= extent || side >= extent) return false;
    const auto x = alongY ? side : edge;
    const auto y = alongY ? edge : side;
    const int u = edge & 0xffff;
    const int v = side & 0xffff;
    const int kind = level.attribute(x >> 16, y >> 16, 9) >> 4;
    switch (kind) {
    case 0: case 5: case 6: case 7:
        return true;
    case 1:
        return u < 0x4000 || u >= 0xc000 ||
               (span >= 0 ? v > 0xc000 : v < 0x4000);
    case 3: case 9:
    case 4: case 10: {
        const int start = v >> 10;
        const int end = start + span;
        const int target = (kind == 4 || kind == 10) ? 63 - (u >> 10) : u >> 10;
        return target < std::min(start, end) || target > std::max(start, end);
    }
    default:
        return false;
    }
}

}

void move_player_axis(const Level& level, CameraPose& pose, bool alongY, int delta) {
    auto& axis = alongY ? pose.y : pose.x;
    const std::int64_t cross = alongY ? pose.x : pose.y;
    const auto candidate = std::int64_t(axis) + delta;
    const auto edge = candidate + (delta > 0 ? footprint : -footprint);
    const auto first = cross - footprint;
    // The original counts 51 transverse units, including the first endpoint.
    constexpr int width = 51;
    const int span = std::min(width, 64 - (static_cast<std::uint16_t>(first) >> 10));
    if (!passable(level, alongY, edge, first, span)) return;
    if (span < width && !passable(level, alongY, edge, cross + footprint, span - width)) return;
    if (level.occupied(alongY ? cross : candidate, alongY ? candidate : cross)) return;
    axis = static_cast<std::uint32_t>(candidate);
}
}
