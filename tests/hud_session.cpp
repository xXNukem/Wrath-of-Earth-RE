#include "test_check.h"
#include "app/hud_session.h"
#include "app/test_poses.h"
#include "render/level_renderer.h"
#include "app/play_input.h"
#include "render/helmet.h"
#include "render/level_assets.h"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using woe_test::require;

void check_contrast_retry(woe::Helmet& helmet, woe::LevelAssets& world) {
    woe::HudReadouts inputs;
    inputs.contrastRamp = 4;
    const auto saved = world.planes.colors;
    for (int attempt = 0; attempt < 2; ++attempt) {
        woe_test::expect_rejection<std::out_of_range>(
            [&] { helmet.set_contrast(inputs, world.palette, world.planes.colors); },
            "Invalid ramp cached as active");
        require(world.planes.colors == saved, "Rejected ramp modified the world palette");
    }
    inputs.contrastRamp = 2;
    require(helmet.set_contrast(inputs, world.palette, world.planes.colors), "Contrast retry");
    woe::HudPage page;
    page.screen = std::numeric_limits<int>::max();
    woe_test::expect_rejection<std::out_of_range>([&] { helmet.present(page); }, "Invalid page index");
    page.screen = 4;
    page.drawing.push_back({woe::HudOpcode::line, {0x80000000u, 0, 0, 1, 1}, 0, {}});
    woe_test::expect_rejection<std::out_of_range>([&] { helmet.present(page); }, "Invalid page coordinate");
    page.drawing.clear();
    helmet.present(page);
}

void check_adjustments(woe::HudSession& hud) {
    using woe::HudMode;
    hud.state.brightness = 100;
    hud.state.contrastRamp = 3;
    hud.contrast(std::numeric_limits<int>::max());
    require(hud.state.brightness == 0 && hud.state.contrastRamp == 0, "Contrast upper limit");
    hud.contrast(std::numeric_limits<int>::min());
    require(hud.state.brightness == 100 && hud.state.contrastRamp == 3, "Contrast lower limit");

    hud.select(HudMode::search);
    hud.cycle_mode(-8);
    require(hud.state.mode == HudMode::powerSave, "Backwards mode wrap");
    hud.cycle_mode(std::numeric_limits<int>::max());
    const int steps = std::numeric_limits<int>::max() % 7;
    require(static_cast<int>(hud.state.mode) == (6 + steps) % 7, "Mode offset overflow");
}
}
int main(int argc,char** argv) try {
    using namespace woe;
    if (argc!=2 && argc!=3) return 2;
    const auto assets=std::filesystem::path(argv[1]);
    auto world=LevelAssets::load(assets);
    Helmet helmet(assets,Viewport(1));
    PlaySession session(assets);
    const auto pose=world.level.start_pose();
    PlaySimulation sim(pose,world.level,world.camera,session,world.items,world.actors);
    HudSession hud(helmet.resources(),session.random,session.player,sim.sonar,world.archive());
    const std::vector<std::uint32_t> backdrop(256*164,0x123456ff);
    const auto normal=helmet.compose(backdrop);
    sim.attach_hud(hud);
    session.player.condition(SuitSystem::battery)=0x1000;
    sim.reset(0);
    sim.advance(32000000);
    require(sim.elapsed_ticks()==0,"Gameplay advanced during the briefing");
    require(session.player.condition(SuitSystem::battery)==0x1000,"Suit advanced during the briefing");
    const auto step=[&](unsigned ticks){while(ticks--) hud.advance(1);};
    require(hud.modal(),"Missing initialization briefing");
    for (unsigned i=0;i<512 && hud.page.drawing.empty();++i) step(1);
    require(hud.page.screen==0 && hud.page.drawing.size()==5,"First briefing page");
    const auto capture=[&](int page) {
        helmet.present(hud.page);
        if(argc!=3) return;
        const auto& pixels=helmet.compose(std::vector<std::uint32_t>(256*164));
        std::ofstream out(std::string(argv[2])+std::to_string(page),std::ios::binary);
        out.exceptions(std::ios::badbit | std::ios::failbit);
        for(int y=0;y<240;++y) for(int x=0;x<320;++x) {
            const auto v=pixels[2*y*640+2*x];
            out.put(char(v>>24));out.put(char(v>>16));out.put(char(v>>8));
        }
        out.close();
    };
    step(24);
    require(!hud.page.portrait,"Portrait updated before 25 ticks");
    step(1);
    require(hud.page.portrait==5,"Incorrect briefing speaker");
    capture(1);
    step(2560-25);
    require(hud.page.drawing.front().args[0]==2,"First wait expired early");
    step(1);
    require(hud.page.drawing.size()==5 && hud.page.drawing.front().args[0]==283,"Second briefing page");
    step(50);capture(2);
    // Expiration uses >, a fresh key press also releases the wait.
    sim.key(SDL_SCANCODE_F8,true);
    for (unsigned i=0;i<128 && hud.page.light!=6;++i) step(1);
    require(hud.page.fadingOut && hud.page.light==6,"H0 palette transition");
    capture(3);
    step(300);
    require(!hud.modal() && hud.state.message.empty(),"Helmet restoration");
    helmet.present(hud.page);
    require(helmet.compose(backdrop)==normal,"Briefing pixels survived H4 restoration");
    sim.advance(64000000);
    require(!session.player.infrared_active(), "Briefing dismissal latched F8");
    sim.key(SDL_SCANCODE_F8,false);
    sim.key(SDL_SCANCODE_F6,true);
    require(hud.state.mode==HudMode::automap,"F6 automap");
    hud.move(-108,-39);  // Inside MARK.
    require(!hud.button(130,pose) && !hud.state.mapMarks[0],"Release activated an area");
    require(hud.button(2,pose) && hud.state.mapMarks[0]==HudPoint{int(pose.x>>16),int(pose.y>>16)},"MARK press");
    hud.button(2,pose);
    require(!hud.state.mapMarks[1],"Duplicate mark");
    hud.move(0,14);hud.button(2,pose);
    require(!hud.state.mapMarks[0],"CLEAR press");
    hud.move(20,33);hud.button(2,pose); // Inclusive upper left corner of right arrow.
    require(bool(hud.state.mapOrigin),"Right arrow boundary");
    hud.move(-12,8);hud.button(2,pose);
    require(!hud.state.mapOrigin,"Map centre");
    hud.move(164,-100);hud.button(2,pose);
    require(sim.sonar.radius()==2,"Radius button");
    sim.reset(0);
    sim.key(SDL_SCANCODE_TAB,true);
    sim.key(SDL_SCANCODE_RIGHT,true);
    sim.key(SDL_SCANCODE_UP,true);
    sim.advance(16000000);
    require(hud.state.mapOrigin && sim.pose().x==pose.x && sim.pose().y==pose.y &&
            sim.pose().heading==pose.heading,"Tab scroll leaked into motion");
    const auto origin=*hud.state.mapOrigin;
    sim.key(SDL_SCANCODE_R,true);
    sim.advance(32000000);
    require(sim.sonar.radius()==3 && (*hud.state.mapOrigin)[1]==origin[1] &&
            sim.pose().heading==pose.heading,"Radius must consume Up before Tab panning");
    sim.key(SDL_SCANCODE_TAB,false);
    sim.advance(48000000);
    require(sim.pose().heading!=pose.heading && sim.pose().x==pose.x && sim.pose().y==pose.y,
            "Radius must retain horizontal turning");
    sim.reset(48000000);
    sim.key(SDL_SCANCODE_F1,true);
    require(hud.state.mode==HudMode::search,"F1 search");
    const auto mine=test_poses("mine-entrance").front();
    LevelRenderer scene(world,1);
    scene.render(mine);
    const auto target=scene.use_targets();
    require(target.wall && target.wall->x==79 && target.wall->y==0 && target.wall->face==1,"Mine test pose");
    sim.relocate(mine,0);
    sim.set_use_targets(target);
    sim.key(SDL_SCANCODE_SPACE,true);
    sim.advance(16000000);
    sim.key(SDL_SCANCODE_SPACE,false);
    std::vector<std::uint8_t> locked;
    for (char c:std::string("MINE ENTRANCE LOCKED")) locked.push_back(c==' '?253:c-'A');
    require(hud.state.message==locked && !hud.state.speaker,"Locked entrance text");
    helmet.update(world.level,mine,world.camera.direction(mine.heading),sim.stride_phase(),sim.elapsed_ticks(),hud.state);
    capture(4);
    step(768); require(!hud.state.message.empty(),"Message expired early");
    step(1); require(hud.state.message.empty(),"Message did not expire");
    step(7); require(hud.state.speaker && hud.state.speaker->bank==1,"Queued portrait");
    const auto identity=hud.state.speaker->messageId;
    sim.key(SDL_SCANCODE_F9,true);
    hud.advance(4);
    require(hud.state.message==locked && !hud.state.speaker,"Previous message");
    step(768+1+7);
    require(hud.state.speaker && hud.state.speaker->messageId!=identity,"Portrait did not restart");
    hud.contrast(-25);
    require(helmet.set_contrast(hud.state,world.palette,world.planes.colors),"Missed contrast change");
    require(!helmet.set_contrast(hud.state,world.palette,world.planes.colors),"Redundant palette upload");
    sim.key(SDL_SCANCODE_F5,true);
    sim.key(SDL_SCANCODE_8,true);
    require(hud.state.selectedSystem==7,"systems keyboard selection");
    hud.move(40-(*hud.state.cursor)[0],29-(*hud.state.cursor)[1]);
    hud.button(2,sim.pose());
    require(!hud.state.selectedSystem,"systems pointer selection");
    sim.key(SDL_SCANCODE_F6,true);
    sim.sonarVisibility=[&](CameraPose p)->const SonarCells& { return scene.sonar_visibility(p); };
    session.player.condition(SuitSystem::battery)=0x3000;
    sim.reset(0);
    sim.key(SDL_SCANCODE_S,true);sim.advance(16000000);
    require(session.player.condition(SuitSystem::battery)<0x80,"S failed to spend live battery");
    hud.move(54-(*hud.state.cursor)[0],69-(*hud.state.cursor)[1]);
    session.player.condition(SuitSystem::battery)=0x3000;
    hud.button(2,sim.pose());sim.advance(32000000);
    require(session.player.condition(SuitSystem::battery)<0x80,"SONAR area failed to spend live battery");
    sim.reset(0);
    sim.key(SDL_SCANCODE_F2,true);
    const auto point = [&](int x, int y) { sim.pointer(x-(*hud.state.cursor)[0],y-(*hud.state.cursor)[1]); };
    const auto active = [&] { return session.player.infrared_active(); };
    session.player.condition(SuitSystem::battery) = 0x1000;
    point(307,40);
    sim.button(129);
    point(308,40);
    sim.button(1);
    sim.advance(32000000);
    require(!active(), "Infrared press or outside release");
    sim.button(129);
    sim.key(SDL_SCANCODE_F8,true);
    sim.advance(64000000);
    require(!active(), "HUD release and F8 should cancel");
    point(312,112);
    sim.button(130);
    sim.advance(80000000);
    require(!active(), "Immediate infrared switch");
    sim.advance(96000000);
    require(active(), "HUD blocked by keyboard cooldown");
    sim.button(129);
    sim.button(130);
    sim.advance(128000000);
    require(active(), "Multiple releases collapsed");
    sim.button(129);
    sim.reset(0);
    sim.advance(32000000);
    require(active(), "Focus reset toggled infrared");
    sim.button(129);
    sim.advance(64000000);
    require(!active(), "Left release failed to exit infrared");
    sim.advance(192000000);
    sim.key(SDL_SCANCODE_F8,true);
    sim.key(SDL_SCANCODE_F6,true);
    sim.advance(224000000);
    require(active() && hud.state.mode == HudMode::automap, "F8 and panel selection");
    check_adjustments(hud);
    check_contrast_retry(helmet, world);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
