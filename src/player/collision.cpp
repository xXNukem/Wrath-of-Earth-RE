#include "player/collision.h"
#include <vortex/world/actor_motion.h>
#include "world/level.h"
#include <vortex/core/geometry/grid_contact.h>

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
    case 4: case 10:
        return !vortex::GridContact<64,1024>::intersectsDiagonal(kind==4 || kind==10,u,v,span);
    default:
        return false;
    }
}

bool clear_terrain(const Level& level,bool alongY,std::int64_t candidate,std::int64_t cross,int delta,Footprint foot) {
    const auto edge=candidate+(delta>0?foot.leading:-foot.leading);
    return vortex::GridContact<64,1024>::leadingEdge(edge,cross,foot.transverse,foot.width,[&](auto e,auto side,int span) {
        return passable(level,alongY,e,side,span,foot.projectile);
    });
}
}

vortex::effects::CollisionQuery projectile_terrain(Level& level) {
    using namespace vortex::effects;
    return {[](void* context,Vec3 from,Vec3 to)->std::optional<Impact> {
        const auto& world=*static_cast<const Level*>(context);
        const bool alongY=from.y!=to.y;
        const auto axis=std::int64_t(alongY ? to.y : to.x);
        const auto cross=std::int64_t(alongY ? to.x : to.y);
        const int delta=int(axis)-int(alongY ? from.y : from.x);
        if (clear_terrain(world,alongY,axis,cross,delta,{0xc00,0x1000,7,true})) return {};
        return Impact{from,{},0,Surface::Wall};
    },&level};
}

bool player_passage(const Level& level,bool alongY,std::int64_t candidate,std::int64_t cross,int delta) {
    return clear_terrain(level,alongY,candidate,cross,delta,{0x6400,0x6800,51,false}) &&
           !level.occupied(alongY ? cross : candidate,alongY ? candidate : cross);
}

std::int64_t move_player_axis(const Level& level,bool alongY,std::uint32_t& axis,std::int64_t cross,int delta) {
    return vortex::attemptAxis(alongY,axis,cross,delta,[&](auto y,auto p,auto other,auto d) {
        return player_passage(level,y,p,other,d);
    });
}
}
