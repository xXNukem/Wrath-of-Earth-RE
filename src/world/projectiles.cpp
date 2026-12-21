#include "world/projectiles.h"
#include "resources/instances.h"
#include "resources/projectile_catalog.h"

#include <array>
#include <cstdint>
#include <stdexcept>
#include <optional>

namespace woe {
Projectiles::Launch Projectiles::describe(std::uint32_t x,std::uint32_t y,const ProjectileDefinition& def,
        vortex::IncrementalLine line,std::optional<unsigned> owner,std::optional<unsigned> target) {
    return {{x, y, def.lifetime, line, def.impactBase, def.impactCount, 14, (def.projectileType & 128) != 0},
            {{},
             unsigned(def.projectileType & 127),
             target,
             owner,
             owner && *owner != launcherOwner && def.correctsCourse,
             def.power,
             def.impactSound,
             ++serial_}};
}

bool Projectiles::fire_scripted(CameraPose source,const ProjectileDefinition& definition) {
    // At 78F8h all 23 calls select one of DD48h's four axial dispatchers.
    constexpr std::array<int,4> dx{1,0,-1,0}, dy{0,1,0,-1};
    const auto quadrant=source.heading>>10;
    if ((source.heading&1023) || quadrant>=4)
        throw std::runtime_error("Unsupported script projectile heading");
    if (!launch(describe(source.x, source.y, definition, vortex::IncrementalLine(dx[quadrant], dy[quadrant]),
                         launcherOwner, {})))
        return false;
    muzzle(records().back(), dx[quadrant], dy[quadrant]);
    return true;
}

bool Projectiles::fire_actor(unsigned owner,const EntitySpriteInstance& actor,const ProjectileDefinition& def,CameraPose player) {
    auto dx = std::int64_t(player.x) - actor.x(), dy = std::int64_t(player.y) - actor.y();
    vortex::IncrementalLine line(dx,dy);
    // EFBAh halves the quadrant code for axial launches. DD48h dispatches 8..11 as +X,+Y,-X,-Y.
    if (!dx || !dy) {
        dy = dy < 0 ? -1 : dx < 0 ? 1 : 0;
        dx = dy ? 0 : 1;
        line = vortex::IncrementalLine(dx, dy);
    }
    if (!launch(describe(actor.x(), actor.y(), def, line, owner, {}))) return false;
    muzzle(records().back(), dx, dy);
    return true;
}
}
