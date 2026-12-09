#include "app/campaign_replay.h"
#include "app/play_level.h"
#include "app/test_poses.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace woe;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void tap(PlaySimulation& sim,SDL_Scancode key) { sim.key(key,true); sim.key(key,false); }
void check(const std::filesystem::path& dir) {
    PlaySession session(dir);
    Helmet helmet(dir,Viewport{});
    PlayLevel play(dir,0,{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& level=play.assets.level;
    auto& hud=play.hud.emplace(helmet.resources(),session.random,session.player,sim.sonar,play.assets.archive());
    sim.attach_hud(hud);
    for (unsigned i=0;i<32 && hud.modal();++i) hud.advance(4096);
    require(!hud.modal() && !session.inventory.count(7),"Initial inventory or briefing");
    const auto aim=[&](CameraPose p) {
        sim.relocate(p,0);
        play.scene.render(p);
        auto targets=play.scene.use_targets();
        sim.set_use_targets(targets);
        return targets.wall;
    };
    prepare_replay(CampaignReplay::cards,session,sim,level,0);
    const auto reader=sim.pose();
    auto target=aim(reader);
    require(target && target->x==117 && target->y==72 && target->face==1,"Projected DOS card reader");
    tap(sim,SDL_SCANCODE_F4);
    tap(sim,SDL_SCANCODE_1);
    tap(sim,SDL_SCANCODE_U);
    require(level.attribute(117,72,3)==0x56 && level.panels()[14].raw[3]==0xc2 &&
            session.inventory.count(7)==1,"Rejected red card");
    tap(sim,SDL_SCANCODE_2);
    auto away=reader;
    away.heading^=0x800;
    aim(away);
    tap(sim,SDL_SCANCODE_U);
    require(session.inventory.count(8)==1 && level.attribute(117,72,3)==0x56,"Wrong wall accepted");
    aim(reader);
    tap(sim,SDL_SCANCODE_U);
    tap(sim,SDL_SCANCODE_U);
    require(level.attribute(117,72,3)==0x57 && level.panels()[14].raw[3]==0x42 &&
            session.inventory.count(7)==1 && !session.inventory.count(8),"Green card consumption and door lock");

    // A real +08h handler transfers the carried blue card only once.
    const auto& speaker=level.instances().entities.at(13);
    require(speaker.effect()==9,"Original carried card");
    auto atSpeaker=CameraPose{unsigned(speaker.x()),unsigned(speaker.y()-0x9000),0};
    sim.relocate(atSpeaker,0);
    session.scenario->variables[4]=4;
    require(level.nearby_speaker(atSpeaker)==13,"Speaker proximity");
    tap(sim,SDL_SCANCODE_T);
    require(hud.modal() && speaker.effect()==0xff && session.inventory.count(9)==1 &&
            session.scenario->variables[4]==6,"Live entity transfer");
    hud.advance(6000);
    tap(sim,SDL_SCANCODE_T);
    require(session.inventory.count(9)==1,"Repeated transfer");

    // Level 001 uses 16h, 27h and 2Dh in the same cell-entry event.
    play.change_level(1,&helmet);
    session.inventory.insert(14);
    session.inventory.insert(14);
    session.scenario->variables[4]=11;
    level.update_cell({0x348000,0x158000,0});
    require(session.inventory.count(14)==2,"DOS bitwise AND with an even item count");
    session.inventory.insert(14);
    level.update_cell({0x348000,0x148000,0});
    require(!session.inventory.count(14) && session.scenario->variables[4]==17 &&
            level.ground_objects().at(78).raw[1]==42 && level.ground_objects().at(78).raw[2]==25,
            "Scripted removal of duplicates and relocation of the ground record");

    // The blue card stays in the inventory when the level 002 switch is toggled.
    play.change_level(2,&helmet);
    tap(sim,SDL_SCANCODE_F4);
    tap(sim,SDL_SCANCODE_2);
    require(session.inventory.slots()[1]==9,"Transferred card did not survive load");
    target=aim({0x728000,0x3b8000,0});
    require(target && target->x==115 && target->y==59 && target->face==0,"Blue card reader");
    tap(sim,SDL_SCANCODE_U);
    require(level.attribute(115,59,3)==80 && level.attribute(106,49,3)==3 &&
            level.attribute(107,48,1)==36 && level.attribute(107,48,5)>>4==10,"Blue card terrain changes");
    tap(sim,SDL_SCANCODE_U);
    require(level.attribute(115,59,3)==79 && level.attribute(106,49,3)==8 &&
            session.inventory.count(9)==1,"Reusable blue card");

    play.change_level(3,&helmet);
    for (unsigned panel:{69,73,68,71}) {
        UseTargets hit;
        hit.centeredPanels={panel};
        level.item_event(ScriptEvent::itemUse,20,sim.pose(),hit);
    }
    require(session.scenario->variables[7]==16 && level.countdown()==std::array<unsigned,2>{5,0},
            "Four scripted cutter switches did not arm countdown");
    level.advance_countdown(4);
    require(level.countdown()==std::array<unsigned,2>{4,59} && session.scenario->variables[511]==252,
            "DOS fractional timer borrow");
    play.change_level(5,&helmet);
    require(!level.countdown(),"Countdown display survived level entry");
    const auto pick=[&](unsigned x,unsigned y) {
        sim.relocate({(x<<16)+0x8000,(y<<16)+0x8000,0},0);
        tap(sim,SDL_SCANCODE_P);
    };
    pick(92,114);
    tap(sim,SDL_SCANCODE_F4);
    const auto selectItem=[&](unsigned id) {
        const auto& slots=session.inventory.slots();
        auto it=std::find(slots.begin(),slots.end(),id);
        require(it!=slots.end(),"Missing collected item");
        tap(sim,static_cast<SDL_Scancode>(SDL_SCANCODE_1+(it-slots.begin())));
    };
    selectItem(13);
    target=aim({0x5d8000,0x128000,0});
    require(target && target->x==94 && target->y==18 && target->face==0,"Module socket");
    tap(sim,SDL_SCANCODE_U);
    require(!session.inventory.count(13) && level.primary_material(2,146,0)==248,
            "Module consumed and face material changed");
    const unsigned sources[][2]={{1,126},{2,126},{3,126},{1,125},{2,125}};
    const unsigned sockets[][3]={{19,22,85},{122,53,83},{44,97,86},{102,88,84},{67,67,82}};
    for (unsigned i=0;i<5;++i) {
        pick(sources[i][0],sources[i][1]);
        selectItem(21);
        const auto& socket=sockets[i];
        sim.relocate({(socket[0]<<16)+0x8000,(socket[1]<<16)+0x8000,0},0);
        tap(sim,SDL_SCANCODE_U);
        const auto& record=level.instances().cells.at(socket[2]).raw;
        require(!session.inventory.count(21) && session.scenario->variables[2]==i+1 &&
                record[0]==socket[0] && record[1]==socket[1],"Consumed charge and relocated sprite");
    }
    aim({0x5a8000,0x198000,0x400});
    sim.button(2);
    require(level.requested_level()==6,"Exit after five original charges");

    play.change_level(10,&helmet);
    // 00A also uses expression 1Ah to match original seven-byte cell record 576.
    pick(109,26);
    selectItem(47);
    sim.relocate({0x398000,0x378000,0xc00},0);
    aim(sim.pose());
    tap(sim,SDL_SCANCODE_U);
    require(session.inventory.count(47)==1,"Disc consumed away from reader");
    aim({0x398000,0x378000,0x400});
    tap(sim,SDL_SCANCODE_U);
    require(!session.inventory.count(47) && session.scenario->variables[256]==200,"Disc reader target 576");
    auto tour=test_poses("alien-key");
    target=aim(tour[0]);
    require(target && target->x==106 && target->y==127 && target->face==2,"Projected alien exit");
    sim.button(2);
    require(!level.requested_level(),"Exit without key");
    aim(tour[1]);
    tap(sim,SDL_SCANCODE_P);
    tap(sim,SDL_SCANCODE_P);
    require(session.inventory.count(46)==1,"Key from the original ground list");
    tap(sim,SDL_SCANCODE_F4);
    tap(sim,SDL_SCANCODE_0);
    require(session.inventory.slots()[9]==Inventory::empty,"Unrelated selected slot");
    aim(tour[2]);
    sim.key(SDL_SCANCODE_SPACE,true);
    sim.advance(16000000);
    require(sim.ready_to_load() && level.requested_level()==11 && !session.inventory.count(46),
            "00A exit did not consume the unselected key");
    play.change_level(*level.requested_level(),&helmet);
    require(level.number()==11 && sim.pose().x==level.start_pose().x && session.scenario->variables[257]==2 &&
            session.inventory.count(7)==1 && session.inventory.selected()==9,"00B entry and inventory preservation");
}
}
int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    check(argv[1]);
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
