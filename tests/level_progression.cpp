#include "test_check.h"
#include "app/play_input.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "level_fixture.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace woe;
using woe_test::require;

using level_fixture::center;

void progression_limits() {
    using namespace level_fixture;
    Bytes decoded(0x31422);
    std::fill_n(decoded.begin()+0x29800,0x400,0xff);
    Bytes script(0x18);
    script[6]=0x18;
    const auto attempt=[&](unsigned number, const Bytes& instructions) {
        auto program=script;
        program.insert(program.end(),instructions.begin(),instructions.end());
        return load_fixture(decoded,0,scenario_tail(program),"im021b-limits.rsc",number);
    };
    // 09h evaluates even an operand whose value would subsequently be discarded.
    auto invalid=attempt(0,{9,0xff,4});
    woe_test::expect_rejection<std::runtime_error>(
        [&] { invalid.update_interaction(4, true, {}); }, "Invalid operand accepted");
    require(!invalid.requested_level(),"Invalid operand accepted");
    auto last=attempt(11,{3,0,1,0,2,0,42,9,0,0,4});
    woe_test::expect_rejection<std::out_of_range>(
        [&] { last.update_interaction(4, true, {}); }, "Transition beyond 00B");
    require(!last.requested_level() && last.attribute(1,2,3)==0,"Transition beyond 00B");
    Inventory inventory;
    ItemCatalog catalog{};
    auto badGrant=attempt(0,{3,0,1,0,2,0,42,0x1c,0,0x0d,0x1c,0,0x7f,4});
    badGrant.bind_inventory(inventory,catalog);
    woe_test::expect_rejection<std::out_of_range>(
        [&] { badGrant.update_interaction(4, true, {}); }, "Invalid item grant committed a partial event");
    require(!inventory.count(13) && badGrant.attribute(1,2,3)==0 &&
            badGrant.take_hud_commands().empty(),"Invalid item grant committed a partial event");
    for (unsigned i=0;i<Inventory::capacity;++i) inventory.insert(7);
    auto full=attempt(0,{3,0,1,0,2,0,42,0x1c,0,13,4});
    full.bind_inventory(inventory,catalog);
    full.update_interaction(4,true,{});
    require(inventory.count(7)==10 && full.attribute(1,2,3)==0 &&
            full.take_hud_commands().empty(),"Full inventory published a scripted grant");
    std::filesystem::remove("im021b-limits.rsc");
}

void campaign(const char* root) {
    const CameraPose arrivals[] = {
        {0x218200,0x7b8200,0xee8},{0x068200,0x7e8200,0xe1a},{0x726600,0x7c8e00,0x81c},
        {0x087600,0x7b9600,0xc2f},{0x116a00,0x787e00,0x130},{0x038a00,0x786a00,0xbf0},
        {0x028200,0x778200,0x18c},{0x489600,0x706e00,0x810},{0x746a00,0x1a9600,0xfa4},
        {0x406200,0x025a00,0x48c},{0x7e5200,0x219600,0x98c},{0x429600,0x0c6a00,0x7f0}
    };
    PlaySession play(root);
    const auto& session=play.scenario;

    unsigned next=0;
    for (unsigned i=0;i<LevelData::level_count;++i) {
        require(next==i,"Wrong successor");
        auto assets=LevelAssets::load(root,next,session);
        auto& level=assets.level;
        const auto p=level.start_pose();
        require(p.x==arrivals[i].x && p.y==arrivals[i].y && p.heading==arrivals[i].heading,"Arrival pose");
        LevelRenderer scene(assets,1);
        scene.render(p);
        if (i==6) require(session->variables[2]==5 && play.player.health==0xb321,"005 state on arrival");
        level.initialize_script(p);
        if (i==6) require(!session->variables[2] && session->variables[4]==5,"006 initialization after 005");
        const auto entry=level.take_hud_commands();
        if (i==0 || i==4) {
            const auto page=std::find_if(entry.begin(),entry.end(),[](const auto& cmd){return cmd.op==HudOpcode::screen;});
            require(page!=entry.end() && page->args[0]==(i==0?0:9) && entry.back().op==HudOpcode::restore,"Entry briefing");
        } else if (i==1 || i==3 || i==5) {
            require(entry.size()==1 && entry[0].op==HudOpcode::message && !entry[0].glyphs.empty(),"Entry message");
        }
        level.initialize_script(p);
        require(level.take_hud_commands().empty(),"Repeated entry");
        level.update_cell(p);
        level.update_periodic(64,p);
        require(!level.requested_level(),"Arrival triggered an exit");
        const auto use=[&](int x,int y,unsigned face) {
            level.update_use(256,true,{{},WallTarget{x,y,face},{}},p);
        };
        const auto blocked=[&]{ require(!level.requested_level(),"Exit without required condition"); };
        switch(i) {
        case 0: use(4,0,2); blocked(); use(4,0,1); break;
        case 1: use(114,2,3); break;
        case 2: use(20,0,1); break;
        case 3:
            level.update_cell(center(8,113)); blocked();
            session->variables[7]=16;
            level.update_cell(center(8,113)); blocked(); // unchanged cell
            level.update_cell(center(8,114)); break;
        case 4: {
            const auto aim=center(126,13);
            auto view=aim; view.heading=0xc00;
            scene.render(view);
            const auto target=scene.use_targets();
            require(std::find(target.centeredPanels.begin(),target.centeredPanels.end(),5)!=target.centeredPanels.end(),"Panel 5 outside use targets");
            level.update_use(256,true,target,view); blocked();
            session->variables[0]=5;
            level.update_use(256,true,{},view); blocked();
            level.update_use(256,true,target,view); break;
        }
        case 5: {
            require(!session->variables[2],"005 initialization");
            use(90,26,2); blocked();
            session->variables[2]=5;
            play.player.health=0xb321;
            PlaySimulation sim(p,level,assets.camera,play,assets.items,assets.actors);
            sim.reset(0);
            sim.set_use_targets({{},WallTarget{90,26,2},{}});
            // The previous unsuccessful use started the original 100h-tick cooldown.
            level.update_use(256,false,{},p);
            sim.key(SDL_SCANCODE_SPACE,true);
            sim.advance(16000000);
            break;
        }
        case 6: {
            require(session->variables[2]==1 && session->variables[4]==5,"006 first periodic after 005");
            level.update_cell(center(55,114)); blocked();
            PlaySimulation sim(center(56,114),level,assets.camera,play,assets.items,assets.actors);
            sim.reset(0);
            sim.advance(16000000);
            break;
        }
        case 7:
            level.update_cell(center(61,112)); blocked();
            session->variables[5]=7;
            level.update_cell(center(60,112));
            session->variables[3]=1; level.update_cell(center(61,112)); blocked();
            require(level.take_reposition().has_value(),"007 alternate branch failed to relocate");
            session->variables[3]=0; level.update_cell(center(60,112)); level.update_cell(center(61,112)); break;
        case 8: {
            auto other=LevelAssets::load(root,i);
            other.level.update_use(4,true,{{},WallTarget{18,127,2},{}},p);
            require(other.level.requested_level()==9,"008 alternate exit wall");
            use(19,127,1); blocked(); use(19,127,2); break;
        }
        case 9: use(0,44,3); break;
        case 10: {
            PlaySimulation sim(p,level,assets.camera,play,assets.items,assets.actors);
            use(106,127,2); blocked();
            sim.relocate(center(22,121),0);
            sim.key(SDL_SCANCODE_P,true);
            require(play.inventory.count(46)==1,"Key pickup at DOS position");
            play.inventory.select(9);
            use(106,127,2);
            require(!play.inventory.count(46),"Item removal was not committed");
            break;
        }
        case 11:
            level.update_cell(p); level.update_periodic(64,p); blocked();
            require(session->variables[257]==2,"Final entry script"); return;
        }
        if (!level.requested_level()) throw std::runtime_error("Missed exit from level "+std::to_string(i));
        next=*level.requested_level();
    }
}
}
int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    progression_limits();
    campaign(argv[1]);
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
