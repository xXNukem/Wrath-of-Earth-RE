#pragma once
#include <cstdint>

namespace woe {
class Level;
// Commit a clear step and return the attempted coordinate for the other axis's DOS probe.
std::int64_t move_player_axis(const Level& level, bool alongY, std::uint32_t& axis,
                              std::int64_t cross, int delta);
}
