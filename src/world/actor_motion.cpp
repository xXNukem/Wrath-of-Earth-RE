#include "world/actor_decision.h"
#include "world/level.h"
#include "resources/dos_data.h"
#include "resources/instances.h"

#include <vortex/world/actor_motion.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace woe {
namespace {
// D121h dispatch order. Odd headings test both axes before committing either.
struct Heading { int dx,dy; bool yFirst; };
constexpr std::array<Heading,8> headings={{{0,1,false},{-1,1,false},{-1,0,false},{-1,-1,true},
                              {0,-1,false},{1,-1,false},{1,0,false},{1,1,true}}};

bool actor_passage(const Level& level,EntitySpriteInstance& actor,bool vertical,
                   int edge,int side,int span) {
    constexpr unsigned extent=128<<16;
    if (unsigned(edge)>=extent || unsigned(side)>=extent) return false;
    const unsigned x=(vertical?side:edge)>>16, y=(vertical?edge:side)>>16;
    if (!actor.door_link()) actor.set_contact_cell(x+(y<<8));
    const auto a9=level.attribute(x,y,9);
    const int kind=a9>>4;
    switch (kind) {
    case 0: case 5: case 6: case 7: break;
    case 3: case 4: case 9: case 10:
        if (!Level::TerrainContact::intersectsDiagonal(kind==4 || kind==10,edge,side,span)) break;
        if (kind<8) return false;
        [[fallthrough]];
    case 8:
        actor.raw[15]|=8;
        return false;
    default: return false;
    }
    return (a9&15)!=9;
}
}

void Level::place_actor(unsigned ordinal,std::int32_t x,std::int32_t y) {
    auto& actor=instances_.entities.at(ordinal);
    vortex::ActorGrid{128,128,1<<16,occupants_}.place(ordinal,
        vortex::GridPosition{actor.x(),actor.y()},{x,y});
    actor.set_position(x,y);
}

bool Level::step_actor(unsigned ordinal,const ActorStep& step) {
    auto& actor=instances_.entities[ordinal];
    const auto h=headings.at(actor.orientation());
    const int distance=64*std::min<unsigned>(step.ticks,128);
    vortex::ActorGrid grid{128,128,1<<16,occupants_};
    vortex::GridActorPose pose{{actor.x(),actor.y()},actor.orientation(),actor.group()};
    const vortex::BoxBounds player{{double(step.player.x)-0x8000,double(step.player.y)-0x8000},
                                   {double(step.player.x)+0x8000,double(step.player.y)+0x8000}};
    const auto result=grid.move(ordinal,pose,{h.dx,h.dy,distance,actor.movement_repeats(),h.yFirst},
        [&](auto p,bool vertical,int sign) {
            return TerrainContact::passage(vertical?p.y:p.x,vertical?p.x:p.y,sign,body_footprint,
                [&](int edge,int side,int span) {
                    return actor_passage(*this,actor,vertical,edge,side,span);
                });
        },[&](auto p,int oldCell) {
            return occupied(p.x,p.y,0xd000,oldCell) ||
                   player.contains({double(p.x),double(p.y)},vortex::BoxBoundary::halfOpen);
        },vortex::PhaseTrigger::sampled,0,[&](const auto& current) {
            actor.set_position(current.position.x,current.position.y);
        });
    return result.contact==vortex::ActorContact::none;
}

ActorDecision Level::update_actor(unsigned ordinal,const ActorStep& step) {
    auto& actor=instances_.entities.at(ordinal);
    if (actor.dispatch()==4 || actor.dispatch()==5) {
        // ECB8h runs in actor order after the shared animation clock. A zero-length
        // sequence releases its cell on this dispatch even without a clock advance.
        if (actor.dispatch() == 4 &&
            dos_data::signed_byte(actor.group()) >= dos_data::signed_byte(actor.state4_limit())) {
            vortex::ActorGrid{128,128,1<<16,occupants_}.release({actor.cell_x()<<16,actor.cell_y()<<16});
            actor.raw[15]=5;
            actor.raw[17]=0;
        }
        doors.maintain_actor_link(actor,false,*this); // ED00h also handles corpses.
        return {};
    }
    auto decision=decide_actor(actor,*this,step,ordinal);
    while (decision.move) {
        if (step_actor(ordinal,step)) break;
        if (!(actor.dispatch()&8)) {
            blocked_actor(actor,step);
            break;
        }
        actor.raw[17]=0;
        if (!doors.request_for_actor(actor)) break;
        // 2F79h selects the head's sound at the contacted leaf, including a linked child.
        const auto key = door_sound(actor.door_link()/PanelInstance::stride, false);
        const auto cell = actor.contact_cell();
        play_at({key, 0x15}, cell & 255, cell >> 8, step.player);
        // ED70h falls through to the wait handler, spending this dispatch's PIT ticks.
        decision=decide_actor(actor,*this,step,ordinal);
    }
    return decision;
}

void Level::update_actors(const ActorStep& step) {
    for (unsigned i=0;i<instances_.entities.size();++i) update_actor(i,step);
}
}
