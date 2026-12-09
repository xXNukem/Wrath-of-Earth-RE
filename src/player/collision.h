#pragma once
#include <cstdint>
#include <vortex/effects/contact.h>

namespace woe {
class Level;
// The query borrows the active level. Endpoints represent one axial step in DOS 16.16 units.
vortex::effects::CollisionQuery projectile_contacts(Level&);
// Commit a clear step and return the attempted coordinate for the other axis's DOS probe.
std::int64_t move_player_axis(const Level& level, bool alongY, std::uint32_t& axis,
                              std::int64_t cross, int delta);
}
