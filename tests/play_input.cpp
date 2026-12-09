#include "app/play_input.h"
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
CameraPose replay(Level& level,const CameraProjection& projection,unsigned frameMS,PlaySession& session,const ItemCatalog& items) {
    PlaySimulation sim({64u<<16,64u<<16,0},level,projection,session,items);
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
    PlaySession session(dir), other(dir);
    check(same(replay(level,camera,7,session,items),replay(level,camera,111,other,items)),"frame-dependent trajectory");
    PlaySession live(dir);
    PlaySimulation atSpawn(level.start_pose(),level,camera,live,items);
    live.player.condition(SuitSystem::battery)=0x1000;
    atSpawn.reset(0);
    atSpawn.advance(16*ms);
    check(live.player.condition(SuitSystem::battery)==0x1019,"live player recharge at spawn");
    atSpawn.reset(5000*ms);
    check(live.player.condition(SuitSystem::battery)==0x1019,"focus reset suit condition");
    const CameraPose start{64u<<16,64u<<16,0};
    for (auto modifier:{SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT}) {
        PlaySimulation strafe(start,level,camera,session,items);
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
    PlaySimulation sim(start,level,camera,session,items);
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
