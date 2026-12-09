#include "app/play_level.h"
#include "app/campaign_replay.h"
#include <iostream>
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

namespace {
using namespace woe;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }

void verify(const std::filesystem::path& dir,bool metal) {
    PlaySession session(dir);
    Helmet helmet(dir,Viewport(1));
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
#endif
    PlayLevel play(dir,5,{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& level=play.assets.level;
    auto& weapons=session.weapons;
    auto& shots=level.projectiles;
    auto& hud=play.hud.emplace(helmet.resources(),session.random,session.player,sim.sonar,play.assets.archive());
    sim.attach_hud(hud);
    const CameraPose origin{6062080,7503872,0};
    sim.relocate(origin,0);
    auto tap=[&](SDL_Scancode code){sim.key(code,true);sim.key(code,false);};
    auto select=[&](unsigned id){weapons.advance(400);tap(SDL_Scancode(SDL_SCANCODE_1+id));};
    auto trigger=[&](){tap(SDL_SCANCODE_RCTRL);};
    auto charge=[&](WeaponSupply s){return weapons.charge(s,session.player);};
    tap(SDL_SCANCODE_LCTRL);
    require(shots.records().empty(),"Ctrl outside attack mode");
    tap(SDL_SCANCODE_F2);
    for (unsigned i=0;i<40;++i) hud.advance_instruments(4,level,origin);
    select(0);
    trigger();
    const auto& records=shots.records();
    require(records.size()==1 && records.back().life==166 && records.back().firstFrame,"005 birth");
    shots.advance(level,2);
    require(records.back().x==6068224 && records.back().y==7503872 && records.back().life==165,"005 first DOS substep");
    trigger();
    require(records.size()==1 && weapons.reload_ticks()==120,"Reload blocks repeated Ctrl");
    for (int id:{0,2,3}) weapons.collect_ammo(play.assets.items.items[id]);
    for (int i=0;i<3;++i) weapons.collect_ammo(play.assets.items.items[3]);
    for (int id=1;id<=4;++id) {
        select(id);
        trigger();
        require(records.back().type==0x38+id && records.back().life==weapons.catalog[id].lifetime,"Straight launch type/life");
    }
    require(charge(WeaponSupply::battery)==0xf601 && charge(WeaponSupply::plasma)==0x3801 &&
            charge(WeaponSupply::rockets)==0x3001,"005 real launch costs");
    select(5);
    trigger();
    require(records.size()==5 && !weapons.reload_ticks(),"No lock");
    const std::vector<SightCandidate> four{{0,128,0x50000,false},{1,96,0x40000,false},
                                          {2,160,0x30000,false},{3,112,0x20000,false}};
    sim.update_sight({four.front()});
    trigger();
    require(records.size()==6 && records.back().target==0 && charge(WeaponSupply::homing)==0xf000,"005 single lock");
    shots.advance(level,2);
    require(records.back().x==6055936 && records.back().y==7497728 && records.back().life==1665,"005 guided DOS substep");
    select(6);
    sim.update_sight(four);
    trigger();
    require(records.size()==10 && charge(WeaponSupply::homing)==0xb004,"Four individual DOS debits");
    for (unsigned i=0;i<4;++i) require(records[6+i].target==i,"Four original 005 instances, insertion order");
    WeaponSight plasma;
    plasma.update(3,2,{four[1]},false);
    require(plasma.column==96 && plasma.locks[0]->entity==1,"Plasma tracks before launch");
    Projectiles plasmaFlight;
    weapons.advance(400);
    weapons.select(3);
    plasma.update(3,2,{{1,8,0x50000,false}},false);
    plasmaFlight.fire(weapons,session.player,session.random,play.assets.camera,origin,plasma);
    plasma.update(3,2,{{2,248,0x50000,false}},false);
    plasmaFlight.advance(level,8);
    const auto& bolt=plasmaFlight.records().at(0);
    require(!bolt.target && !bolt.impact && bolt.x==origin.x+4*0x1800 && bolt.y>origin.y,
            "Tracking plasma retains its launch direction after the sight moves");
    WeaponSight smart;
    smart.update(6,0,{{0,100,0x28000,true},{1,128,0x11f9a,false},four[3]},true);
    require(smart.locks[0]->entity==3 && !smart.locks[1],"Smart hostile and depth filters");

    prepare_replay(campaign_replay("005-salvo"),session,sim,level,0);
    sim.advance(20000000);
    require(sim.pose().x==0x88000 && sim.pose().y==0x5a8000,"Salvo replay survives entry script");
    select(6);
    play.scene.render(sim.pose());
    sim.update_sight(play.scene.sight_candidates());
    trigger();
    require(records.size()==14 && charge(WeaponSupply::homing)==0xc003,"005 four locks from actual world projection");

    play.change_level(0,nullptr);
    require(shots.records().empty() && weapons.reload_ticks()==400,"Transition retires level shots only");
    auto launch=[&](CameraPose pose) {
        sim.relocate(pose,0);
        weapons.advance(400);
        weapons.select(0);
        shots.fire(weapons,session.player,session.random,play.assets.camera,pose,{});
        shots.advance(level,2);
    };
    const CameraPose door{0x128000,0x37f800,0x400};
    launch(door);
    require(records.back().impact && records.back().y==3667968 && records.back().impact_frame()==97,"000 closed leaf 50");
    const CameraPose eye{door.x,door.y-0x20000,door.heading};
    const auto scenePixels=[&] { return play.scene.render(eye).pixels; };
    const auto initialImpact=scenePixels();
#ifdef WOE_GPU
    if (metal) {
        gpu.emplace(helmet);
        play.scene.initialize_gpu(gpu->device.get());
        play.scene.render_gpu(gpu->world.colorTarget(),eye);
        gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,initialImpact);
    }
#endif
    shots.advance(level,26);
    require(records.back().impact_frame()==97,"Thirteen impact substeps");
    shots.advance(level,2);
    require(records.back().impact_frame()==98,"Fourteenth substep changes frame");
    require(scenePixels()!=initialImpact,"Impact frames change actual world pixels");
    shots.advance(level,112);
    require(records.empty() && scenePixels()!=initialImpact,"Impact expires after five frames");
    launch({door.x,0x37dd00,384});
    require(records.back().impact && records.back().x==door.x+0x1800 && records.back().y==0x37dd00,
            "Closed door stops second axis after accepted first axis");
    shots.advance(level,128);
    shots.advance(level,12);
    require(level.doors.use(50),"000 door activation");
    for (int i=0;i<7;++i) level.doors.update(30,18,55);
    launch(door);
    require(!records.back().impact && records.back().y==3674112,"000 open leaf 50");
    const auto before=scenePixels();
    shots.presented();
    const auto flight=scenePixels();
    require(before!=flight,"Flight sprite becomes visible on following presentation");
#ifdef WOE_GPU
    if (gpu) {
        play.scene.render_gpu(gpu->world.colorTarget(),eye);
        gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,flight);
    }
#endif
    launch({0x7f800,0x58000,0});
    require(records.back().impact && records.back().x==522240 && records.back().y==360448,"000 wall");
    launch({0xf6800,0x18000,0});
    require(level.occupied(0xf8000,0x18000) && records.back().impact,"000 occupied entity");
    Projectiles pool;
    for (unsigned i=0;i<257;++i) {
        weapons.advance(400);
        pool.fire(weapons,session.player,session.random,play.assets.camera,door,{});
    }
    require(pool.records().size()==256 && !weapons.reload_ticks(),"Full DOS pool rejects launch without cooldown");
    play.change_level(5,nullptr);
    prepare_replay(CampaignReplay::salvo,session,sim,level,0);
    sim.advance(20000000);
    tap(SDL_SCANCODE_F2);
    select(0);
    sim.key(SDL_SCANCODE_LCTRL,true);
    require(weapons.reload_ticks()==120,"Held Ctrl launches immediately");
    sim.advance(473000000);
    require(weapons.reload_ticks()==4,"Held Ctrl waits during reload");
    sim.advance(489000000);
    require(weapons.reload_ticks()==120,"Held Ctrl launches after 120 simulation ticks");
    sim.key(SDL_SCANCODE_LCTRL,false);
    sim.advance(1000000000);
    require(!weapons.reload_ticks(),"Trigger release stops automatic fire");

}
}

int main(int argc,char** argv) try {
    if (argc!=3) return 2;
    const bool metal=std::string(argv[2])=="metal";
    if (metal && !SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    verify(argv[1],metal);
    if (metal) SDL_Quit();
} catch (const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
