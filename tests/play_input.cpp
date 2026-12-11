#include "app/campaign_replay.h"
#include "app/test_poses.h"
#include "world/level.h"
#include "resources/rsc_archive.h"
#include "resources/texture_library.h"
#include <filesystem>
#include <stdexcept>
#include <iostream>

namespace {
using namespace woe;
constexpr std::uint64_t ms=1000000;
void check(bool valid,const char* why) { if (!valid) throw std::runtime_error(why); }
bool same(CameraPose a,CameraPose b) {
    return a.heading==b.heading && a.x==b.x && a.y==b.y;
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
    check(same(replay(level,camera,7,session,items,actors),replay(level,camera,111,other,items,actors)),"frame-dependent trajectory");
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
        if (door) check(waited && crossed,"Manual replay failed to cross both leaves through the play loop");
        else check(same(actorsInPlay.pose(),start) && scenario.actor(17).x()>0x5f8900 &&
                   scenario.actor(17).state()==3 && contact && run.player.condition(SuitSystem::shield)<0xffff,"Manual Rad-out camera and pursuit to effective contact");
        if (!door) {
            run.player.health=0x0601;
            run.player.condition(SuitSystem::shield)=run.player.condition(SuitSystem::bioSupport)=0;
            for (unsigned frame=1;frame<=200 && !actorsInPlay.game_result();++frame)
                actorsInPlay.advance(now+=16*ms);
            check(run.player.dead() && actorsInPlay.game_result()==2,"Rad-out contact reaches the same defeat result");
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
        check(same(sim.pose(),start) && launched && hitPlayer && run.player.condition(SuitSystem::shield)<0xffff && resumed && phases==std::vector<unsigned>{0,1,2,3},
              "Subducator manual pose, visible attack phases and return to pursuit");
    }
    PlaySession live(dir);
    PlaySimulation atSpawn(level.start_pose(),level,camera,live,items,actors);
    live.player.condition(SuitSystem::battery)=0x1000;
    atSpawn.reset(0);
    atSpawn.advance(16*ms);
    check(live.player.condition(SuitSystem::battery)==0x1019,"live player recharge at spawn");
    atSpawn.reset(5000*ms);
    check(live.player.condition(SuitSystem::battery)==0x1019,"focus reset suit condition");
    const CameraPose start{64u<<16,64u<<16,0};
    for (auto modifier:{SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT}) {
        PlaySimulation strafe(start,level,camera,session,items,actors);
        strafe.reset(0);
        strafe.key(SDL_SCANCODE_LALT,true);
        strafe.key(SDL_SCANCODE_LEFT,true);
        strafe.advance(16*ms);
        check(strafe.pose().heading==0 && strafe.pose().y==start.y+0x800,"Alt+Left");
        strafe.key(modifier,true);
        strafe.key(SDL_SCANCODE_RIGHT,true);
        strafe.advance(32*ms);
        check(strafe.pose().y==start.y+0x1400,"Shift strafe and left priority");
        strafe.key(SDL_SCANCODE_LEFT,false);
        strafe.advance(48*ms);
        check(strafe.pose().y==start.y+0x800 && strafe.pose().x==start.x,"Alt+Right");
        strafe.key(SDL_SCANCODE_LALT,false);
        strafe.advance(64*ms);
        check(strafe.pose().heading==4096-32 && strafe.pose().y==start.y+0x800,"Shift turn after Alt release");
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
    check(first.heading==31 && first.y<start.y,"simultaneous strafe, turn, mouse and Shift");
    sim.key(SDL_SCANCODE_LEFT,false);
    sim.mouse(.5f);
    sim.advance(32*ms);
    check(sim.pose().heading==30,"fractional relative motion");
    sim.key(SDL_SCANCODE_S,true);
    sim.advance(64*ms);
    auto paused=sim.pose();
    sim.reset(5000*ms);
    sim.advance(5100*ms);
    check(same(paused,sim.pose()),"focus recovery retained input, speed or time debt");
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
