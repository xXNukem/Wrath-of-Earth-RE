#include "player/sonar.h"
#include "player/player_state.h"
#include "resources/game_random.h"
#include "world/level.h"

#include <vortex/core/geometry/neighborhood.h>

#include <iterator>
#include <stdexcept>

namespace woe {
void Sonar::update(Level& level,CameraPose pose,PlayerState& player,GameRandom& random,const Visibility& visibility) {
    if (player.hud_status()!=InstrumentStatus::healthy) return;
    auto& charge=player.condition(SuitSystem::battery);
    const auto radar=player.condition(SuitSystem::radar);
    const auto sample=[&](unsigned x,unsigned y) {
        if ((unsigned(random.next())<<8)<radar) level.reveal(x,y);
    };
    if (pending_) {
        if (charge>=0x3000) {
            if (!visibility) throw std::logic_error("Sonar ping requires frame visibility");
            const auto& visible=visibility(pose);
            charge-=0x3000;
            for (unsigned i=0;i<visible.size();++i)
                if (visible[i]) sample(i%128,i/128);
        }
        pending_=false;
    }
    const int x=pose.x>>16,y=pose.y>>16;
    if (x>=128 || y>=128) return;
    const unsigned cell=y*128+x;
    if (lastCell_==cell) return;
    lastCell_=cell;
    constexpr unsigned cost[]={0,0x80,0x100,0x200,0x400,0x800,0x1000,0x2000};
    static_assert(std::size(cost) == radiusCount && cost[0] == 0);
    while (charge<cost[radius_-1]) --radius_;
    charge-=cost[radius_-1];
    vortex::anyNeighbor(128,128,x,y,radius_,true,[&](int col,int row) {
        sample(col,row);
        return false;
    });
}
}
