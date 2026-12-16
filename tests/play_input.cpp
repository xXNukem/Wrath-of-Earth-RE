#include "test_check.h"
#include "app/campaign_replay.h"
#include "app/test_poses.h"
#include "world/level.h"
#include "resources/rsc_archive.h"
#include "resources/texture_library.h"
#include <SDL3/SDL.h>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <vector>

namespace {
using namespace woe;
constexpr std::uint64_t ms=1000000;
using woe_test::require;
bool same(CameraPose a,CameraPose b) {
    return a.heading==b.heading && a.x==b.x && a.y==b.y;
}
void queued_input(PlaySimulation& simulation) {
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER,"dummy",SDL_HINT_OVERRIDE);
    require(SDL_Init(SDL_INIT_VIDEO),"Dummy SDL initialization");
    struct Video { ~Video() { SDL_Quit(); } } video;
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Play input",48,48,0),SDL_DestroyWindow);
    require(bool(window),"Dummy play window");
    vortex::input::SDLInput input(window.get(),{},0);
    require(update_play_input(input,simulation)==InputResult::ready && !input.ready(),"Capture guard");
    require(update_play_input(input,simulation)==InputResult::ready && input.ready(),"Capture startup");
    // Keep the entire batch beyond wall time. The key must start at its
    // timestamp, then move exactly one update before the queued release.
    const auto now=SDL_GetTicksNS()+1000*ms;
    simulation.reset(now);
    const auto start=simulation.pose();
    const auto push=[&](SDL_Scancode code,bool down,unsigned time,bool repeat=false) {
        SDL_Event event{};
        event.type=down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID=input.windowId();
        event.key.scancode=code;
        event.key.repeat=repeat;
        event.key.timestamp=now+time*ms;
        require(SDL_PushEvent(&event),"Play key enqueue");
    };
    push(SDL_SCANCODE_W,true,1);
    push(SDL_SCANCODE_LEFT,true,3,true);
    SDL_Event motion{};
    motion.type=SDL_EVENT_MOUSE_MOTION;
    motion.motion.windowID=input.windowId();
    motion.motion.timestamp=now+8*ms;
    motion.motion.xrel=2;
    require(SDL_PushEvent(&motion),"Play pointer enqueue");
    push(SDL_SCANCODE_W,false,16);
    push(SDL_SCANCODE_F12,true,17);
    push(SDL_SCANCODE_ESCAPE,true,18);
    require(update_play_input(input,simulation,true,2,1)==InputResult::next_pose,"Pose tour did not stop dispatch");
    require(simulation.pose().x>start.x && simulation.pose().heading==4092 && simulation.elapsed_ticks()==4,
          "Queued player motion, repeat policy or pointer scale");
    require(update_play_input(input,simulation)==InputResult::quit,"Escape after tour was consumed");
    // Finish the interrupted poll cycle before queuing the next frame.
    require(update_play_input(input,simulation)==InputResult::ready,"Drain tour");
    bool panel=false;
    for (bool expected : {true,false}) {
        push(SDL_SCANCODE_F12,true,19);
        push(SDL_SCANCODE_F12,true,19,true);
        push(SDL_SCANCODE_F12,false,19);
        require(update_play_input(input,simulation,false,1,1,nullptr,1,&panel)==InputResult::ready &&
                panel==expected,"F12 profile toggle");
    }
}
CameraPose replay(Level& level,const CameraProjection& projection,unsigned frameMS,PlaySession& session,const ItemCatalog& items,const ActorCatalog& actors) {
    PlaySimulation sim({64u<<16,64u<<16,0},level,projection,session,items,actors);
    sim.reset(0);
    for (unsigned t=0;t<=1000;++t) {
        if (t==10 || t==45 || t==113 || t==387 || t==448 || t==810) {
            sim.advance(t*ms);
            if (t==10) sim.key(SDL_SCANCODE_W,true);
            if (t==45) sim.key(SDL_SCANCODE_A,true);
            if (t==113) { sim.key(SDL_SCANCODE_RIGHT,true); sim.key(SDL_SCANCODE_LSHIFT,true); }
            if (t==387) sim.mouse(18.75f);
            if (t==448) { sim.key(SDL_SCANCODE_RIGHT,false); sim.key(SDL_SCANCODE_A,false); }
            if (t==810) sim.key(SDL_SCANCODE_W,false);
        }
        if (t%frameMS==0) sim.advance(t*ms);
    }
    sim.advance(1000*ms);
    return sim.pose();
}
}

int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    std::filesystem::path dir=argv[1];
    RscArchive archive(dir/"WOE.RSC");
    TextureLibrary lib(dir/"WOE.LIB");
    auto level=Level::load(archive,0,lib.size());
    auto camera=CameraProjection::load(archive);
    const auto items=ItemCatalog::load(archive,dir/"WOE.EXE");
    const auto actors=ActorCatalog::load(dir/"WOE.EXE");
    PlaySession session(dir), other(dir);
    {
        PlaySession live(dir);
        auto map=Level::load(archive,0,lib.size());
        PlaySimulation motion({64u<<16,64u<<16,4090},map,camera,live,items,actors);
        motion.reset(0);
        motion.key(SDL_SCANCODE_LEFT,true);
        auto prior=motion.pose();
        auto visual=prior;
        unsigned repeats=0, visualRepeats=0;
        for (unsigned frame=1;frame<=144;++frame) {
            motion.advance(frame*1000000000ull/144);
            const auto pose=motion.pose();
            repeats+=same(prior,pose);
            const auto sample=motion.visual_pose();
            visualRepeats+=same(visual,sample);
            require(same(pose,motion.pose()) && ((sample.heading-visual.heading+4096)&4095)<32,
                    "Visual sample mutated simulation or took the long arc");
            visual=sample;
            prior=pose;
        }
        std::cout << "144 Hz: ticks=" << motion.elapsed_ticks() << " repeated=" << repeats << " interpolated=" << visualRepeats << '\n';
        require(visualRepeats<=3,"Repeated visual rotation after initial step");
        motion.reset(1000000000ull);
        motion.controls(true,false);
        const auto still=motion.pose();
        motion.mouse(9);
        require(motion.visual_pose().heading==((still.heading-9)&4095) && same(motion.pose(),still),
                "Immediate mouse preview");
        require(repeats==80 && motion.elapsed_ticks()==256,"Original fixed-step cadence");
        motion.advance(1016*ms);
        require(motion.visual_pose().heading==motion.pose().heading,"Applied mouse delta twice");
        motion.relocate({64u<<16,64u<<16,0},0);
        const auto origin=motion.pose();
        require(same(origin,motion.visual_pose()),"Reposition retained interpolation history");
        motion.key(SDL_SCANCODE_W,true);
        motion.advance(24*ms);
        const auto middle=motion.visual_pose();
        require(middle.x>origin.x && middle.x<motion.pose().x,"Movement did not interpolate");
        motion.reset(25*ms);
        require(same(motion.pose(),motion.visual_pose()),"Focus reset retained old movement");
    }
    // Both runs advance actors and scripts. Start each from a freshly loaded level.
    auto otherLevel = Level::load(archive, 0, lib.size());
    const auto fast = replay(level, camera, 7, session, items, actors);
    const auto slow = replay(otherLevel, camera, 111, other, items, actors);
    require(same(fast, slow), "frame-dependent trajectory");
    for (bool door:{false,true}) {
        auto scenario=Level::load(archive,0,lib.size());
        PlaySession run(dir);
        const auto start=door ? scenario.start_pose() : test_poses("rad-out").at(0);
        PlaySimulation actorsInPlay(start,scenario,camera,run,items,actors);
        scenario.initialize_script(start);
        actorsInPlay.reset(0);
        if (door) prepare_replay(campaign_replay("000-actor-door"),run,actorsInPlay,scenario,0);
        bool waited=false, crossed=false, contact=false;
        scenario.onAttackHit=[&](const AttackHit& hit) {
            if (hit.kind==AttackHitKind::contact && hit.owner==17) contact=true;
        };
        std::uint64_t now=0;
        for (unsigned frame=1;frame<=600;++frame) {
            actorsInPlay.advance(now+=16*ms);
            const auto& rad=scenario.actor(17);
            waited|=rad.dispatch()==10 && rad.door_link()==450;
            if (door && rad.cell_y()>56) { crossed=true; break; }
            if (!door && contact) break;
        }
        if (door) require(waited && crossed,"Manual replay failed to cross both leaves through the play loop");
        else require(same(actorsInPlay.pose(),start) && scenario.actor(17).x()>0x5f8900 &&
                   scenario.actor(17).state()==3 && contact && run.player.condition(SuitSystem::shield)<0xffff,"Manual Rad-out camera and pursuit to effective contact");
        if (!door) {
            run.player.health=0x0601;
            run.player.condition(SuitSystem::shield)=run.player.condition(SuitSystem::bioSupport)=0;
            for (unsigned frame=1;frame<=200 && !actorsInPlay.game_result();++frame)
                actorsInPlay.advance(now+=16*ms);
            require(run.player.dead() && actorsInPlay.game_result()==2,"Rad-out contact reaches the same defeat result");
        }
    }
    {
        auto scenario=Level::load(archive,5,lib.size());
        PlaySession run(dir);
        const auto start=test_poses("subducator").at(0);
        PlaySimulation sim(start,scenario,camera,run,items,actors);
        sim.reset(0);
        std::vector<unsigned> phases;
        bool resumed=false, launched=false, hitPlayer=false;
        scenario.onAttackHit=[&](const AttackHit& hit) {
            if (hit.kind==AttackHitKind::player && hit.owner==54) hitPlayer=true;
        };
        for (unsigned frame=1;frame<=120;++frame) {
            sim.advance(frame*16*ms);
            const auto& actor=scenario.actor(54);
            for (const auto& shot:scenario.projectiles.records())
                if (shot.owner==54 && shot.type==0x3f && actor.group()==2) launched=true;
            if (actor.dispatch()==3 && (phases.empty() || phases.back()!=actor.group()))
                phases.push_back(actor.group());
            if (!phases.empty() && actor.dispatch()==2) { resumed=true; break; }
        }
        require(same(sim.pose(),start) && launched && hitPlayer && run.player.condition(SuitSystem::shield)<0xffff && resumed && phases==std::vector<unsigned>{0,1,2,3},
              "Subducator manual pose, visible attack phases and return to pursuit");
    }
    for (bool coarse : {false,true}) {
        auto scenario = Level::load(archive,0,lib.size());
        PlaySession run(dir);
        PlaySimulation keys(scenario.start_pose(),scenario,camera,run,items,actors);
        keys.reset(0);
        auto& condition = run.player.condition(SuitSystem::infrared);
        condition = 0x8000;
        run.player.condition(SuitSystem::battery) = 0x1000;
        keys.key(SDL_SCANCODE_F8,true);
        keys.advance(16*ms); // Rejected hold starts no repeat delay.
        condition = 0xffff;
        keys.advance(32*ms);
        require(!run.player.infrared_active(), "Early infrared activation");
        const auto colors = run.lighting->colors();
        const auto selector = run.lighting->selector(37);
        keys.advance(48*ms);
        require(run.player.infrared_active(), "Held F8 did not retry");
        if (!coarse) {
            keys.key(SDL_SCANCODE_F8,false);
            for (unsigned pass = 4; pass <= 10; ++pass) keys.advance(pass*16*ms);
            keys.key(SDL_SCANCODE_F8,true);
        }
        keys.advance(12*16*ms);
        require(keys.elapsed_ticks() == 48 && run.player.infrared_active(), "Early F8 repeat");
        require(run.lighting->colors() == colors && run.lighting->selector(37) == selector,
                "Infrared advanced lighting");
        keys.advance(13*16*ms);
        require(!run.player.infrared_active(), "F8 repeat after ten visits");
        keys.reset(13*16*ms);
        keys.advance(25*16*ms);
        require(!run.player.infrared_active() && run.lighting->colors() != colors,
                "Focus retained F8 or lighting did not resume");
    }
    PlaySession live(dir);
    PlaySimulation atSpawn(level.start_pose(),level,camera,live,items,actors);
    live.player.condition(SuitSystem::battery)=0x1000;
    atSpawn.reset(0);
    atSpawn.advance(16*ms);
    require(live.player.condition(SuitSystem::battery)==0x1019,"live player recharge at spawn");
    atSpawn.reset(5000*ms);
    require(live.player.condition(SuitSystem::battery)==0x1019,"focus reset suit condition");
    const CameraPose start{64u<<16,64u<<16,0};
    for (auto modifier:{SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT}) {
        PlaySimulation strafe(start,level,camera,session,items,actors);
        strafe.reset(0);
        strafe.key(SDL_SCANCODE_LALT,true);
        strafe.key(SDL_SCANCODE_LEFT,true);
        strafe.advance(16*ms);
        require(strafe.pose().heading==0 && strafe.pose().y==start.y+0x800,"Alt+Left");
        strafe.key(modifier,true);
        strafe.key(SDL_SCANCODE_RIGHT,true);
        strafe.advance(32*ms);
        require(strafe.pose().y==start.y+0x1400,"Shift strafe and left priority");
        strafe.key(SDL_SCANCODE_LEFT,false);
        strafe.advance(48*ms);
        require(strafe.pose().y==start.y+0x800 && strafe.pose().x==start.x,"Alt+Right");
        strafe.key(SDL_SCANCODE_LALT,false);
        strafe.advance(64*ms);
        require(strafe.pose().heading==4096-32 && strafe.pose().y==start.y+0x800,"Shift turn after Alt release");
    }
    PlaySimulation sim(start,level,camera,session,items,actors);
    sim.reset(0);
    sim.key(SDL_SCANCODE_D,true);
    sim.key(SDL_SCANCODE_LEFT,true);
    sim.key(SDL_SCANCODE_RSHIFT,true);
    sim.key(SDL_SCANCODE_LSHIFT,true);
    sim.key(SDL_SCANCODE_RSHIFT,false);
    sim.mouse(1.5f);
    sim.advance(16*ms); // Four PIT ticks.
    const auto first=sim.pose();
    require(first.heading==31 && first.y<start.y,"simultaneous strafe, turn, mouse and Shift");
    sim.key(SDL_SCANCODE_LEFT,false);
    sim.mouse(.5f);
    sim.advance(32*ms);
    require(sim.pose().heading==30,"fractional relative motion");
    sim.key(SDL_SCANCODE_S,true);
    sim.advance(64*ms);
    auto paused=sim.pose();
    sim.reset(5000*ms);
    sim.advance(5100*ms);
    require(same(paused,sim.pose()),"focus recovery retained input, speed or time debt");
    PlaySimulation queued(start,level,camera,session,items,actors);
    queued_input(queued);
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
