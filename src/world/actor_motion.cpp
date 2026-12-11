#include "world/actor_decision.h"
#include "world/level.h"
#include "world/passage_probe.h"
#include <stdexcept>
#include <vortex/core/geometry/incremental_line.h>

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
        if (!crosses_panel_diagonal(kind,edge,side,span)) break;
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
    if (unsigned(x)>=(128u<<16) || unsigned(y)>=(128u<<16))
        throw std::out_of_range("Actor position outside level");
    occupants_.at(128*actor.cell_y()+actor.cell_x())=-1;
    actor.set_position(x,y);
    occupants_.at(128*actor.cell_y()+actor.cell_x())=ordinal;
}

bool Level::step_actor(unsigned ordinal,const ActorStep& step) {
    auto& actor=instances_.entities[ordinal];
    const auto h=headings.at(actor.orientation());
    vortex::IncrementalLine line(h.yFirst?h.dy:h.dx,h.yFirst?h.dx:h.dy);
    int x=actor.x(), y=actor.y();
    const int distance=64*std::min<unsigned>(step.ticks,128);
    const bool terrainClear=line.advance([&](bool secondary,int sign) {
            const bool vertical=secondary!=h.yFirst;
            auto& coordinate=vertical?y:x;
            coordinate+=sign*distance;
            return probe_leading_edge(coordinate+sign*0x6800,vertical?x:y,0x6400,51,
                [&](int edge,int side,int span){ return actor_passage(*this,actor,vertical,edge,side,span); });
        });

    const auto oldCell=128*actor.cell_y()+actor.cell_x();

    const auto overlapsPlayer=[](int axis,std::uint32_t player) {
        const auto delta=std::int64_t(axis)-player;
        return delta>=-0x8000 && delta<0x8000;
    };
    const bool clear=terrainClear && !occupied(x,y,0xd000,oldCell) &&
                     !(overlapsPlayer(x,step.player.x) && overlapsPlayer(y,step.player.y));
    place_actor(ordinal,clear?x:actor.x(),clear?y:actor.y());
    return clear;
}

ActorDecision Level::update_actor(unsigned ordinal,const ActorStep& step) {
    auto& actor=instances_.entities.at(ordinal);
    if (actor.dispatch()==4 || actor.dispatch()==5) {
        // ECB8h runs in actor order after the shared animation clock. A zero-length
        // sequence releases its cell on this dispatch even without a clock advance.
        if (actor.dispatch()==4 && static_cast<std::int8_t>(actor.group())>=static_cast<std::int8_t>(actor.state4_limit())) {
            occupants_.at(128*actor.cell_y()+actor.cell_x())=-1;
            actor.raw[15]=5;
            actor.raw[17]=0;
        }
        doors.maintain_actor_link(actor,false,*this); // ED00h also handles corpses.
        return {};
    }
    auto decision=decide_actor(actor,*this,step,ordinal);
    while (decision.move) {
        bool clear=true;
        for (unsigned repeat=0;repeat<actor.movement_repeats() && clear;++repeat)
            clear=step_actor(ordinal,step);
        if (clear) break;
        if (!(actor.dispatch()&8)) {
            blocked_actor(actor,step);
            break;
        }
        actor.raw[17]=0;
        if (!doors.request_for_actor(actor)) break;
        // ED70h falls through to the wait handler, spending this dispatch's PIT ticks.
        decision=decide_actor(actor,*this,step,ordinal);
    }
    return decision;
}

void Level::update_actors(const ActorStep& step) {
    for (unsigned i=0;i<instances_.entities.size();++i) update_actor(i,step);
}
}
