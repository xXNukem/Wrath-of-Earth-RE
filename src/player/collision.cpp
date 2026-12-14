#include "player/collision.h"
#include "world/level.h"

#include <vortex/world/actor_motion.h>

#include <cstdint>
#include <optional>

namespace woe {
namespace {
bool passable(const Level& level, bool alongY, std::int64_t edge,
              std::int64_t side, int span,bool projectile) {
    constexpr int extent = 128 << 16;
    if (edge < 0 || side < 0 || edge >= extent || side >= extent) return false;
    const auto x = static_cast<unsigned>((alongY ? side : edge) >> 16);
    const auto y = static_cast<unsigned>((alongY ? edge : side) >> 16);
    const int u = edge & 0xffff;
    const int v = side & 0xffff;
    const int kind = level.attribute(x, y, 9) >> 4;
    switch (kind) {
    case 0: case 5: case 6: case 7:
        return true;
    case 1:
        if (projectile && level.attribute(x, y, 4) != 2) return true;
        return u < 0x4000 || u >= 0xc000 ||
               (span >= 0 ? v > 0xc000 : v < 0x4000);
    case 3: case 9:
    case 4: case 10:
        return !Level::TerrainContact::intersectsDiagonal(kind==4 || kind==10,u,v,span);
    default:
        return false;
    }
}

bool clear_terrain(const Level& level,bool alongY,std::int64_t candidate,std::int64_t cross,int delta,
                   vortex::GridFootprint foot,bool projectile) {
    return Level::TerrainContact::passage(candidate,cross,delta,foot,[&](auto edge,auto side,int span) {
        return passable(level,alongY,edge,side,span,projectile);
    });
}

bool valid_endpoint(vortex::effects::Vec3 point) {
    // The host stores a 32-bit 16.16 position. A tentative step may cross zero.
    constexpr double limit = 0x1p32;
    return point.x > -limit && point.x < limit && point.y > -limit && point.y < limit;
}
}

vortex::effects::CollisionQuery projectile_terrain(Level& level) {
    using namespace vortex::effects;
    return {[](void* context,Vec3 from,Vec3 to)->std::optional<Impact> {
        const auto& world=*static_cast<const Level*>(context);
        const Impact blocked{from, {}, 0, Surface::Wall};
        if (!valid_endpoint(from) || !valid_endpoint(to)) return blocked;
        const bool alongY = from.y != to.y;
        const auto previous = static_cast<std::int64_t>(alongY ? from.y : from.x);
        const auto axis = static_cast<std::int64_t>(alongY ? to.y : to.x);
        const auto cross = static_cast<std::int64_t>(alongY ? to.x : to.y);
        // GridContact only needs the sign after truncation to native units.
        const int direction = (axis > previous) - (axis < previous);
        if (clear_terrain(world, alongY, axis, cross, direction, {0xc00, 0x1000, 7}, true)) return {};
        return blocked;
    },&level};
}

bool player_passage(const Level& level,bool alongY,std::int64_t candidate,std::int64_t cross,int delta) {
    return clear_terrain(level,alongY,candidate,cross,delta,Level::body_footprint,false) &&
           !level.occupied(alongY ? cross : candidate,alongY ? candidate : cross);
}

std::int64_t move_player_axis(const Level& level,bool alongY,std::uint32_t& axis,std::int64_t cross,int delta) {
    return vortex::attemptAxis(alongY,axis,cross,delta,[&](auto y,auto p,auto other,auto d) {
        return player_passage(level,y,p,other,d);
    });
}
}
