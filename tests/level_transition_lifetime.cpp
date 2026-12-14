#include "test_check.h"
#include "test_video.h"
#include "play_fixture.h"
#include "app/play_level.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string_view>

#ifdef __APPLE__
#include <sys/resource.h>
#endif

namespace {
using namespace woe;
using woe_test::require;


void compare_world(const Level& live,const Level& cold) {
    require(live.panels().size()==cold.panels().size(),"Panel count");
    for (unsigned i=0;i<live.panels().size();++i)
        require(live.panels()[i].raw==cold.panels()[i].raw && live.doors.state(i)==cold.doors.state(i),"Panel state");
    require(std::equal(live.ground_objects().begin(), live.ground_objects().end(),
                       cold.ground_objects().begin(), cold.ground_objects().end(),
                       [](const auto& a, const auto& b) { return a.raw == b.raw; }), "Ground objects and order");
    const auto& entities=live.instances().entities;
    require(entities.size()==cold.instances().entities.size(),"Object count");
    for (unsigned i=0;i<entities.size();++i)
        require(entities[i].raw==cold.instances().entities[i].raw,"Object state");
    for (int y=0;y<128;++y) for (int x=0;x<128;++x) {
        require(live.attribute(x,y,6)==cold.attribute(x,y,6),"Explored cells");
        const int cx=(x<<16)+0x8000,cy=(y<<16)+0x8000;
        require(live.occupied(cx,cy)==cold.occupied(cx,cy),"Occupancy");
    }
}

void test(const std::filesystem::path& directory,bool metal) {
    PlaySession session(directory);
    Helmet helmet(directory,Viewport{});
    const auto* hudResources=&helmet.resources();
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(helmet);
#endif
    PlayLevel play(directory,5,{},2,1,session);
#ifdef WOE_GPU
    if (gpu) play.scene.initialize_gpu(gpu->device.get());
#endif
    auto& simulation=play.simulation;
    auto& hud = woe_test::attach_hud(play, session, *hudResources);
    simulation.reset(0);
    simulation.key(SDL_SCANCODE_W,true);
    simulation.key(SDL_SCANCODE_D,true);
    simulation.key(SDL_SCANCODE_LEFT,true);
    simulation.advance(16000000);
    const auto speeds=simulation.movement().speeds();
    require(std::all_of(speeds.begin(),speeds.end(),[](int v){return v!=0;}),"Three moving channels");
    auto& player=session.player;
    player.update(0x29-player.exposure_ticks(),0,0,session.random);
    player.health=0xb321;
    for (unsigned i=0;i<8;++i) player.condition(static_cast<SuitSystem>(i))=0xcc01+i;
    while (session.random.position()!=0x223) session.random.next();
    const auto headingCursor=session.actorHeadingRandom.position();
    require(headingCursor!=0,"Live actor decisions consumed the heading table");
    const auto* actorProfile=&play.assets.actors.profile(5,0x97);
    simulation.sonar.adjust(5);
    hud.select(HudMode::automap);
    hud.contrast(-15);
    helmet.set_contrast(hud.state,play.assets.palette,play.assets.planes.colors);
    const auto colors=play.assets.planes.colors;
    auto& variables=session.scenario->variables;
    variables[2]=5;
    variables[144]=0x39;
    auto& level=play.assets.level;
    hud.map_action(HudAction::mark,simulation.pose());
    require(hud.state.mapMarks[0].has_value(),"005 mark");
    level.reveal(7,7);
    require(level.attribute(7,7,6)!=1,"005 exploration changed");
    level.update_use(256,true,{{},WallTarget{90,26,2},{}},simulation.pose());
    require(level.requested_level()==6,"005 original exit");
    // DOS 005→006 retained item 0D. Use the model directly, independently of pickup controls.
    require(session.inventory.insert(13) && session.inventory.insert(13), "Session inventory insertion");
    session.inventory.select(1);
    const auto originalGround = level.ground_objects();
    level.ground_objects().clear();
    const auto* catalog = &play.assets.items;
    play.change_level(*level.requested_level(),&helmet);
    require(level.ground_objects().size() == 92 && session.inventory.slots()[0] == 13 &&
            session.inventory.slots()[1] == 13 && session.inventory.selected() == 1 &&
            &play.assets.items == catalog, "005 to 006 inventory and ground ownership");
    require(!variables[2] && variables[4]==5 && !hud.state.mapMarks[0],"006 script entry and marks");
    play.change_level(5,&helmet);
    require(level.ground_objects().size() == 135 && std::equal(originalGround.begin(), originalGround.end(),
            level.ground_objects().begin(), level.ground_objects().end(),
            [](const auto& a, const auto& b) { return a.raw == b.raw; }), "005 floor on re-entry");
    require(&play.assets.actors.profile(5,level.actor(54).base())==actorProfile,
            "005 actor rebuilt with persistent profile");
    require(level.panels().at(0).raw[8]==0 && level.instances().entities.at(0).dispatch()==0 &&
            level.attribute(7,7,6)==1 && variables[144]==0x39,"005 re-entry sentinels");
    play.change_level(3,&helmet);
    const auto door=level.panels().at(100).raw;
    require(level.doors.use(100),"003 door 100 closed");
    level.doors.update(30,0,0);
    require(level.doors.state(100)!=0,"003 live door moved");
    play.change_level(6,&helmet);
    play.change_level(3,&helmet);
    require(level.panels()[100].raw==door && level.doors.state(100)==0,"003 door 100 re-entry");

    for (int cycle=0;cycle<5;++cycle) for (unsigned i=0;i<LevelData::level_count;++i) {
        const bool infrared = cycle == 1;
        if (infrared != player.infrared_active()) {
            require(player.request_infrared_toggle(), "Campaign infrared switch");
            player.begin_view();
        }
        const auto shading = infrared ? Shading::infrared : Shading::original_static;
        const auto oldPose=simulation.pose();
        hud.map_action(HudAction::mark,oldPose);
        level.reveal(7,7);
        const auto request=vortex::OverlayRequest::worldOnly(scene_width,scene_height);
        const auto render=[&](auto& pixels) {
            play.scene.render_into(pixels,oldPose,shading,0);
            return true;
        };
        require(play.frame.draw(request,render) && play.frame.ready() &&
                play.frame.world()==play.scene.render(oldPose,shading).pixels,"Retained CPU view");
        const auto freeze=vortex::OverlayRequest::worldOnly(scene_width,scene_height,true);
        require(play.frame.draw(freeze,[](auto&){return false;}) && play.frame.retainedBase(),
                "Modal view rerendered the level");
        const auto before=variables;
        play.change_level(i,&helmet);
        require(player.infrared_active() == infrared, "Lost infrared on level replacement");
        require(session.inventory.selected() == 1 && session.inventory.slots()[0] == 13 &&
                session.inventory.slots()[1] == 13, "Campaign inventory persistence");
        const auto targets=play.scene.use_targets();
        require(!play.frame.ready() && play.frame.world().empty() && !targets.door && !targets.wall &&
                targets.centeredPanels.empty() && !play.scene.hud_contact(),"Stale frame or target");
        require(&helmet.resources()==hudResources && hud.state.sonar==&simulation.sonar &&
                !hud.state.mapMarks[0] && !hud.state.mapOrigin && play.assets.planes.colors==colors,"HUD continuity");
        require(simulation.movement().speeds()==speeds && simulation.sonar.radius()==6 &&
                session.random.position()==0x223 && session.actorHeadingRandom.position()==headingCursor && player.exposure_ticks()==0x29,"DOS loader state");
        require(player.health==0xb321 && variables[144]==0x39,"Health and untouched script variable");
        for (unsigned j=0;j<8;++j)
            require(player.condition(static_cast<SuitSystem>(j))==0xcc01+j,"Suit condition");

        auto freshSession=std::make_shared<ScenarioState>();
        freshSession->variables=before;
        auto cold=LevelAssets::load(directory,i,freshSession,{},session.lighting);
        const auto arrival=cold.level.start_pose();
        cold.level.initialize_script(arrival);
        require(variables==freshSession->variables,"Entry variable changes");
        const auto pose=simulation.pose();
        require(pose.x==arrival.x && pose.y==arrival.y && pose.heading==arrival.heading,"Arrival pose");
        compare_world(level,cold.level);
        cold.planes.colors=colors;
        const auto reference=LevelRenderer(cold,1).render({},shading).pixels;
        require(play.scene.render({},shading).pixels==reference,"Warm/cold frame");
        helmet.present(hud.page);
        if (hud.page.screen<0) {
            hud.advance_instruments(20,level,pose);
            helmet.update(level,pose,play.assets.camera.direction(pose.heading),simulation.stride_phase(),
                          simulation.elapsed_ticks(),hud.state);
        }
#ifdef WOE_GPU
        if (gpu) {
            play.scene.render_gpu(gpu->world.colorTarget(),{},shading);
            gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,reference);
            gpu->draw_overlay(helmet);
            gpu->compare(gpu->screen.colorTarget(),helmet.width(),helmet.height(),helmet.compose(reference));
        }
#endif
        require(play.assets.sky.pixels()==cold.sky.pixels(),"Stale panorama");
        for (unsigned slot=0;slot<cold.textures.size();++slot) {
            const auto& live=play.assets.textures[slot];
            const auto& fresh=cold.textures[slot];
            require(bool(live)==bool(fresh) && (!live || live->indices==fresh->indices),"Stale library slot");
        }
        if (i==2) {
            // The real pickup handler clears bit 7 of actor 21. Re-entry restores it.
            const auto& actor=level.actor(21);
            require(actor.allied(),"002 actor affiliation on arrival");
            level.item_event(ScriptEvent::pickup,11,pose);
            require(&actor==&level.actor(21) && !actor.allied() && level.occupied(actor.x(),actor.y()),
                    "002 script and occupancy share the live actor");
        }
        if (i+1==LevelData::level_count) {
            std::cout<<"Campaign "<<cycle+1;
#ifdef __APPLE__
            rusage usage{};
            if (getrusage(RUSAGE_SELF,&usage)==0) std::cout<<", peak RSS "<<usage.ru_maxrss/1024<<" KiB";
#endif
            std::cout<<std::endl;
        }
    }
}
}
int main(int argc,char** argv) try {
    const bool metal = argc == 3 && std::string_view(argv[2]) == "--metal";
    if (argc != 2 && !metal) return 2;
    TestVideo video(metal);
    test(argv[1],metal);
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
