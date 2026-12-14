#include "app/campaign.h"
#include "app/campaign_replay.h"
#include "geometry/viewport.h"
#include "level_fixture.h"
#include "render/helmet.h"
#include "resources/sound.h"
#include "world/camera_pose.h"
#include "test_check.h"

#include <SDL3/SDL_scancode.h>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
using level_fixture::center;

// Controlled integration test. Start at the real wall, panel or trigger cell
// for each exit. Never supply a synthetic use target or request a destination.
void approach(Campaign& game, std::uint64_t now) {
    auto& play = game.level;
    auto& level = play.assets.level;
    auto& sim = play.simulation;
    auto& v = game.session.scenario->variables;
    const auto face = [&](int x, int y, int angle) {
        auto pose = center(x,y);
        pose.heading = angle;
        sim.relocate(pose,now);
        play.scene.prepare_targets(pose,Shading::original_static,sim.item_animation_ticks());
        sim.set_use_targets(play.scene.use_targets());
        sim.key(SDL_SCANCODE_SPACE,true);
    };
    switch (level.number()) {
    case 0: face(4,1,0xc00); break;
    case 1: face(115,2,0x800); break;
    case 2: face(20,1,0xc00); break;
    case 3: prepare_replay(CampaignReplay::exit003,game.session,sim,level,now); break;
    case 4: v[0] = 5; face(126,13,0xc00); break;
    case 5: v[2] = 5; face(90,25,0x400); break;
    case 6: sim.relocate(center(56,114),now); break;
    case 7: v[3] = 0; v[5] = 7; sim.relocate(center(61,112),now); break;
    case 8: face(19,126,0x400); break;
    case 9: face(1,44,0x800); break;
    case 10:
        sim.relocate(center(22,121),now);
        sim.key(SDL_SCANCODE_P,true);
        sim.key(SDL_SCANCODE_P,false);
        require(game.session.inventory.count(46)==1,"Missing real key");
        game.session.inventory.select(9);
        face(106,126,0x400);
        break;
    case 11: prepare_replay(CampaignReplay::finale00b,game.session,sim,level,now); break;
    }
}
}

int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    const std::filesystem::path root(argv[1]);
    Helmet helmet(root,Viewport(1));
    Campaign game(root,1,0,{},1,1,&helmet);
    auto& play = game.level;
    auto& sim = play.simulation;
    auto& level = play.assets.level;
    std::vector<unsigned> scores;
    sim.attach_audio({},[&](MusicCue cue,unsigned number) {
        if (cue==MusicCue::level) scores.push_back(number);
        else if (cue==MusicCue::title) scores.push_back(12);
    });
    game.begin_hud(helmet,HudMode::search,false);
    std::uint64_t now=0;
    sim.reset(now);
    std::vector<std::string> movies;
    const auto step = [&] {
        now+=16666667;
        sim.advance(now);
        auto& program=play.hud->campaign;
        if (sim.modal()) {
            const auto& name=program.resource_name();
            if (program.active() && !name.empty() && (movies.empty() || movies.back()!=name))
                movies.push_back(name);
            sim.key(SDL_SCANCODE_SPACE,true);
            sim.key(SDL_SCANCODE_SPACE,false);
        }
        game.published(false,false);
    };
    for (unsigned i=0;i<12;++i) {
        for (int j=0;j<2000 && sim.modal();++j) step();
        require(!sim.modal() && level.number()==i && !sim.game_result(),"Arrival failed");
        require(scores.size()==i+1 && scores.back()==i,"Level music lifecycle");
        std::cout << "Arrival " << i << '\n';
        approach(game,now);
        bool crossed=false;
        for (int j=0;j<3000 && !sim.game_result();++j) {
            step();
            if (!j) sim.key(SDL_SCANCODE_SPACE,false);
            if (!sim.ready_to_load()) continue;
            require(level.requested_level()==i+1 && i<11,"Wrong exit");
            if (i==10) require(!game.session.inventory.count(46),"Key not consumed");
            play.change_level(*level.requested_level(),&helmet,now);
            crossed=true;
            break;
        }
        require(crossed==(i<11),"Exit did not complete");
    }
    require(sim.game_result()==1 && game.session.player.health==0xffff,"Victory");
    require(scores.size()==13 && scores.back()==12,"Missing title music");
    require(movies==std::vector<std::string>{"A3","A4","A9","A8","ENDGAME.BIN","CREDITS.BIN"},
            "Campaign movie order");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
