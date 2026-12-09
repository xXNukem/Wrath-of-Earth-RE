#include "player/collision.h"
#include "world/level.h"
#include <algorithm>

namespace woe {
namespace {
struct Footprint { int transverse,leading,width; bool projectile; };

bool passable(const Level& level, bool alongY, std::int64_t edge,
              std::int64_t side, int span,bool projectile) {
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
        if (projectile && level.attribute(x>>16,y>>16,4)!=2) return true;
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

bool clear_axis(const Level& level,bool alongY,std::int64_t candidate,std::int64_t cross,int delta,Footprint foot) {
    const auto edge=candidate+(delta>0?foot.leading:-foot.leading);
    const auto first=cross-foot.transverse, last=cross+foot.transverse;
    const int available=64-(static_cast<std::uint16_t>(first)>>10);
    const bool split=available<foot.width;
    return (!split || passable(level,alongY,edge,first,available,foot.projectile)) &&
           passable(level,alongY,edge,last,split?available-foot.width:-foot.width,foot.projectile) &&
           !level.occupied(alongY?cross:candidate,alongY?candidate:cross);
}
}

vortex::effects::CollisionQuery projectile_contacts(Level& level) {
    using namespace vortex::effects;
    return {[](void* context,Vec3 from,Vec3 to)->std::optional<Impact> {
        const auto& world=*static_cast<const Level*>(context);
        const bool alongY=from.y!=to.y;
        const auto axis=std::int64_t(alongY ? to.y : to.x);
        const auto cross=std::int64_t(alongY ? to.x : to.y);
        const int delta=int(axis)-int(alongY ? from.y : from.x);
        if (clear_axis(world,alongY,axis,cross,delta,{0xc00,0x1000,7,true})) return {};
        return Impact{from};
    },&level};
}

std::int64_t move_player_axis(const Level& level,bool alongY,std::uint32_t& axis,std::int64_t cross,int delta) {
    const auto candidate=std::int64_t(axis)+delta;
    if (clear_axis(level,alongY,candidate,cross,delta,{0x6400,0x6800,51,false}))
        axis=static_cast<std::uint32_t>(candidate);
    return candidate;
}
}
