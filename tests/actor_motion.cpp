#include "level_fixture.h"
#include "world/actor_decision.h"
#include "resources/actor_catalog.h"
#include "resources/game_random.h"
#include <stdexcept>

namespace {
using namespace woe;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
CameraPose at(unsigned x,unsigned y) { return {(x<<16)+32768,(y<<16)+32768,0}; }
Level fixture(const Level& world,const std::vector<EntitySpriteInstance>& actors,
              unsigned a9=0,int wallX=60,int wallY=60) {
    auto bytes=world.decoded();
    constexpr unsigned dir=0x29c00, records=dir+24;
    std::fill_n(bytes.begin()+dir,24,0);
    bytes[dir+10]=actors.size();
    bytes[dir+12]=bytes[dir+18]=actors.size()*34;
    unsigned offset=records;
    for (const auto& actor:actors) {
        std::copy(actor.raw.begin(),actor.raw.end(),bytes.begin()+offset);
        offset+=34;
    }
    for (int y=55;y<=65;++y) for (int x=55;x<=65;++x)
        bytes[0x20080+256*y+x]=(x==wallX && y==wallY)?a9:0;
    return level_fixture::load_fixture(bytes,0x1000000,{},"im024d-motion.rsc");
}

void directions(Level& original,ActorStep& step) {
    auto patroller=original.actor(17);
    patroller.raw[15]=1; patroller.raw[16]=0x80;
    const auto mid=at(60,60);
    patroller.set_position(mid.x,mid.y);
    step.player=at(72,73); step.ticks=192; // Original step clamps at 128 PIT.
    constexpr int dx[]={0,-1,-1,-1,0,1,1,1}, dy[]={1,1,0,-1,-1,-1,0,1};
    for (unsigned h=0;h<8;++h) {
        patroller.raw[18]=(h+1)&7;
        patroller.set_position(mid.x+0x800,mid.y-0x800);
        auto world=fixture(original,{patroller},h+1);
        world.update_actors(step);
        const auto& a=world.actor(0);
        require(a.orientation()==h && a.x()==int(mid.x)+3*8192*dx[h] &&
                a.y()==int(mid.y)+3*8192*dy[h],"A9 turn, centre and three capped steps");
    }
    step.ticks=4;
    patroller.raw[18]=7; // Y then X. Veto on X must discard the Y update too.
    patroller.set_position(mid.x+0x1800,mid.y);
    for (unsigned a9:{0x10,0x20,0x09}) {
        auto world=fixture(original,{patroller},a9,61,60);
        world.update_actors(step);
        const auto& a=world.actor(0);
        require(a.x()==patroller.x() && a.y()==patroller.y() && a.orientation()==3 &&
                world.occupied(a.x(),a.y()),"Blocked diagonal, reversal and restored occupancy");
    }
    patroller.raw[18]=6;
    auto neighbour=patroller;
    neighbour.raw[16]=0xc0; neighbour.raw[15]=0;
    patroller.set_position(mid.x,mid.y);
    neighbour.set_position(mid.x+256+0xd000,mid.y);
    auto blocked=fixture(original,{patroller,neighbour});
    blocked.update_actor(0,step);
    require(blocked.actor(0).x()==int(mid.x),"Neighbour D000h inclusive");
    neighbour.set_position(neighbour.x()+1,neighbour.y());
    auto allowed=fixture(original,{patroller,neighbour});
    allowed.update_actor(0,step);
    require(allowed.actor(0).x()==int(mid.x)+256,"Neighbour beyond inclusive radius");
    // A neighbouring cell may already be occupied even outside the proximity box.
    patroller.set_position(mid.x+0x7f00,mid.y);
    neighbour.set_position((61<<16)+0xf800,mid.y);
    auto occupied=fixture(original,{patroller,neighbour});
    occupied.update_actor(0,step);
    require(occupied.actor(0).x()==patroller.x(),"Destination cell ownership");

    patroller.raw[21]=1;
    patroller.set_position((60<<16)+0xb800,mid.y);
    neighbour=patroller;
    neighbour.raw[18]=2;
    neighbour.set_position((61<<16)+0xb800,mid.y);
    auto ordered=fixture(original,{patroller,neighbour});
    step.ticks=128;
    ordered.update_actors(step);
    require(ordered.actor(0).x()==patroller.x()+0x2000 && ordered.actor(1).x()==neighbour.x() &&
            ordered.actor(1).orientation()==6,"Later records see earlier moves in the same pass");
    patroller.raw[21]=3;
    // A patroller outside the encounter square can meet the player on a later repeat.
    patroller.set_position(mid.x,mid.y);
    step.player=mid; step.player.x+=0xa000; step.ticks=128;
    auto player=fixture(original,{patroller});
    player.update_actor(0,step);
    require(player.actor(0).x()==int(mid.x),"Player overlap includes negative 8000h");
}

void pursuit(Level& world,ActorStep& step) {
    step.player=at(100,11); step.ticks=4;
    for (unsigned i=1;i<=3;++i) {
        world.update_actor(17,step);
        const auto& a=world.actor(17);
        require(a.x()==int(0x5f8000+0x300*i) && a.y()==0xb8000 && a.state()==2 &&
                a.orientation()==6 && a.contact_cell()==0x0b5f && a.direction_timer()==1 &&
                step.gameplay.position()==i && !step.heading.position(),"DOS Rad-out east");
    }
    step.player=at(95,11);
    world.update_actor(17,step);
    require(world.actor(17).state()==3 && world.actor(17).orientation()==3 &&
            world.actor(17).x()==0x5f8900 && step.gameplay.position()==4,"DOS contact after pursuit");
}

void double_door(Level& world,ActorStep& step) {
    world.place_actor(17,0x128000,0x378000);
    step.player=at(18,58); step.ticks=32;
    const auto& a=world.actor(17);
    for (int n=1;n<=14;++n) {
        world.update_actor(17,step);
        require(a.door_link()==450 && a.contact_cell()==0x3812 && world.doors.state(50)==world.doors.state(51),
                "DOS door head, contact cell and both leaves");
        if (n<8)
            require(a.dispatch()==10 && a.orientation()==1 && a.direction_timer()==1024-32*n &&
                    a.x()==0x127000 && a.y()==0x379000 && world.doors.state(50)==4u*n &&
                    world.attribute(18,56,9)==0x80 && step.gameplay.position()==5,"DOS wait and closed footprint");
        else
            require(a.dispatch()==2 && a.orientation()==2 && a.direction_timer()==256-32*(n-8) &&
                    a.x()==0x126800-0x1800*(n-8) && a.y()==0x379800 &&
                    world.doors.state(50)==32u && world.attribute(19,56,9)==0x50 &&
                    step.gameplay.position()==unsigned(n-2),"DOS opening, blocked turn and resumed movement");
        require(!step.heading.position(),"Door did not consume heading stream");
        world.doors.update(32,18,58);
    }
}
void door_limits(Level& original,ActorStep& step) {
    auto patroller=original.actor(17);
    patroller.raw[15]=1; patroller.raw[16]=0x80; patroller.raw[18]=6;
    patroller.set_position((60<<16)+0x9800,(60<<16)+0x8000);
    step.player=at(72,73); step.ticks=4;
    auto diagonal=fixture(original,{patroller},0x90,61,60);
    diagonal.update_actor(0,step);
    require(diagonal.actor(0).x()==patroller.x()+3*256 && diagonal.actor(0).dispatch()==1,
            "Diagonal door requested without striking its diagonal");
    patroller.set_position((60<<16)+0x9800,(60<<16)+0x3000);
    auto missing=fixture(original,{patroller},0x90,61,60);
    // No panel in this synthetic cell. Only the wait bit is set on contact.
    missing.update_actor(0,step);
    require(missing.actor(0).dispatch()==9 && missing.actor(0).door_link()==0 &&
            missing.actor(0).x()==patroller.x(),"Missing door contact must not start another door");
    auto waiting=patroller;
    waiting.raw[15]=10;
    waiting.set_door_link(450); waiting.set_direction_timer(4);
    decide_actor(waiting,original,step);
    require(waiting.dispatch()==10 && !waiting.direction_timer(),"Exact equality in door wait");
    decide_actor(waiting,original,step);
    require(waiting.dispatch()==0 && waiting.direction_timer()==1 && waiting.orientation()==2,
            "Door wait borrow resets state and reverses the ordinary heading");

    LevelDoors locked({{{60,60,0,0x82,0,0,255,255,0}},{{61,60,0,6,0,0,255,255,0}}});
    patroller.raw[15]=9; patroller.set_contact_cell(60+256*60);
    require(!locked.request_for_actor(patroller) && patroller.dispatch()==1 &&
            patroller.orientation()==2 && locked.state(0)==0u,"Locked leaf reversal");
    patroller.set_contact_cell(61+256*60);
    require(!locked.request_for_actor(patroller) && !locked.state(1),"Stippled panel is not a door");
}

void measured_crossing(Level& world,ActorStep& step) {
    world.place_actor(17,0x128000,0x378000);
    step.player=at(19,58); step.ticks=32;
    const auto& a=world.actor(17);
    for (unsigned n=1;n<=26;++n) {
        world.sample_animations(step.player);
        world.accrue_animation_ticks(step.ticks);
        world.update_actor(17,step);
        require(a.x()==0x128000 && a.orientation()==0 && a.door_link()==450 &&
                world.doors.state(50)==world.doors.state(51),"DOS crossing heading and linked leaves");
        if (n<8)
            require(a.y()==0x379000 && a.dispatch()==10 && a.direction_timer()==1024-32*n &&
                    step.gameplay.position()==1,"DOS crossing approach and wait");
        else
            require(a.y()==int(0x37a800+0x1800*(n-8)) && a.dispatch()==2 &&
                    a.direction_timer()==736-32*(n-8) && step.gameplay.position()==n-7 &&
                    !step.heading.position() && world.doors.state(50)==32u,"DOS trajectory through open leaves");
        if (n<8) require(!a.group(),"Rad-out waits on the single idle phase");
    }
    require(a.cell_y()==57 && world.occupied(a.x(),a.y()) && !world.occupied(0x128000,0x378000),
            "Crossing transfers occupancy to the far side");
}


}
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    const std::filesystem::path dir=argv[1], rscPath=dir/"WOE.RSC";
    RscArchive rsc(rscPath);
    const auto size=std::filesystem::file_size(dir/"WOE.LIB");
    auto world=Level::load(rsc,0,size);
    const auto catalog=ActorCatalog::load(dir/"WOE.EXE");
    GameRandom gameplay(rscPath),heading(rscPath,RandomTable::actorHeading);
    ActorStep step{{},4,1,false,catalog,gameplay,heading};
    pursuit(world,step);
    world=Level::load(rsc,0,size);
    double_door(world,step);
    world=Level::load(rsc,0,size);
    directions(world,step);
    door_limits(world,step);
    GameRandom crossingRandom(rscPath),crossingHeading(rscPath,RandomTable::actorHeading);
    ActorStep cross{{},4,1,false,catalog,crossingRandom,crossingHeading};
    measured_crossing(world,cross);
}
