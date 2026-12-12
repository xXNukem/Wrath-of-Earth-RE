#include "world/projectiles.h"
#include "resources/instances.h"
#include "resources/projectile_catalog.h"

namespace woe {
bool Projectiles::launch(std::uint32_t x,std::uint32_t y,const ProjectileDefinition& def,
                         vortex::IncrementalLine line,std::optional<unsigned> owner,std::optional<unsigned> target) {
    if (records_.size()>=capacity) return false;
    records_.reserve(capacity);
    records_.push_back({{x,y,def.lifetime,line,false,0,14u*def.impactCount},
                        unsigned(def.projectileType&127),def.impactBase,def.impactCount,target,
                        (def.projectileType&128)!=0,owner,owner && *owner!=launcherOwner && def.correctsCourse,def.power});
    revision_=++nextRevision_;
    return true;
}

bool Projectiles::fire_actor(unsigned owner,const EntitySpriteInstance& actor,const ProjectileDefinition& def,CameraPose player) {
    const auto dx=std::int64_t(player.x)-actor.x(), dy=std::int64_t(player.y)-actor.y();
    vortex::IncrementalLine line(dx,dy);
    // EFBAh halves the quadrant code for axial launches. DD48h dispatches 8..11 as +X,+Y,-X,-Y.
    if (!dx || !dy) {
        if (dy<0) line=vortex::IncrementalLine(0,-1);
        else if (dx<0) line=vortex::IncrementalLine(0,1);
        else line=vortex::IncrementalLine(1,0);
    }
    return launch(actor.x(),actor.y(),def,line,owner,{});
}
}
