#include "test_check.h"
#include "reference_digest.h"
#include "test_video.h"
#include "play_fixture.h"
#include "app/play_level.h"
#include "app/campaign_replay.h"
#include "level_fixture.h"
#include "resources/level_stream.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;

void programs(const std::filesystem::path& dir) {
    CombatLighting light(dir);
    GameRandom rng(dir/"WOE.RSC");
    require(rng.position()==0 && !light.has_colors(),"Initial DOS cursors");
    for (unsigned i=0;i<16;++i) require(light.selector(32+i)==16+i,"Startup selector");
    light.advance(4,rng);
    const unsigned first[]={13,29,16,29,29,18,21,20,16,20,20,17};
    for (unsigned i=0;i<12;++i) require(light.selector(32+i)==first[i],"First copied selector");
    require(rng.position()==2 && light.colors()[0]==Rgb{32,0,0},"First DAC write");
    const auto frozen=light.colors();
    auto expected = rng;
    light.advance(64,rng,true);
    auto observed = rng;
    require(light.colors() == frozen && light.selector(37) == first[5] &&
            observed.position() == expected.position() && observed.next() == expected.next(),
            "Infrared advanced lighting or consumed RNG");
    light.advance(32,rng);
    require(light.colors()==frozen && rng.position()==2,"Expiry at zero must wait");
    light.advance(1,rng);
    // Twelve triples returned by 3C6Ch from VGA ports 3C7h/3C9h after samples 4,32,1.
    const std::array<Rgb,12> dos={{{63,0,0},{47,0,0},{0,38,31},{0,29,24},{0,21,18},{0,29,24},
                                   {0,38,31},{0,46,36},{0,55,42},{0,63,48},{0,55,42},{0,46,36}}};
    require(light.colors()==dos && rng.position()==3 && light.selector(37)==20,"DOS DAC and random phase");
}

void scanout(const std::filesystem::path& dir) {
    auto assets=LevelAssets::load(dir,5);
    auto bytes=assets.level.decoded();
    for (unsigned y=92;y<=94;++y) for (unsigned x=10;x<=13;++x) bytes[256*y+x]=26;
    const auto& original=assets.level.resource();
    std::size_t end=0;
    decode_level_stream(original,16*1024*1024,end);
    const level_fixture::Bytes tail(original.begin()+end,original.end());
    assets.level=level_fixture::load_fixture(bytes,~std::uint64_t{},tail,"im025e-scan.rsc",5);
    assets.level.bind_lighting(std::make_shared<CombatLighting>(dir));
    for (unsigned i=0;i<256;++i) assets.planes.colors[i]=(i*0x01010100u)|255;
    const CameraPose eye{0xe8200,0x5d8200,0x800};
    auto emitter=assets.level.actor(54);
    emitter.set_position(0xb8000,0x5d8000);
    LevelRenderer scene(assets,4);
    const std::uint64_t dos[]={0x0ec0c6c296d10688ULL,0x48bf07f8e4608992ULL};
    std::vector<std::uint32_t> baseline;
    for (unsigned shot=0;shot<2;++shot) {
        if (shot) assets.level.projectiles.fire_actor(54,emitter,assets.actors.projectile(7),eye);
        // A parallel sonar query can be the first consumer after projectile admission.
        require(scene.sonar_visibility(eye).any(),"Sonar sees geometry before the first scene draw");
        const auto frame=scene.render(eye);
        require(woe_test::index_digest(frame.pixels) == dos[shot],"Full DOS scanout at 0866:155Ah");
        if (!shot) baseline=frame.pixels;
        else {
            require(frame.pixels.size() == baseline.size(), "Lighting frame dimensions");
            unsigned changed=0;
            for (std::size_t i=0;i<baseline.size();++i) changed+=baseline[i]!=frame.pixels[i];
            require(changed==6890,"DOS number of relit pixels");
        }
    }
}

void footprint(const std::filesystem::path& dir) {
    auto assets=LevelAssets::load(dir,5);
    auto bytes=assets.level.decoded();
    constexpr unsigned x=11,y=93;
    constexpr int source[3][3]={{1,2,3},{16,8,31},{32,19,47}};
    constexpr int result[3][3]={{1,19,19},{16,0,19},{19,19,19}};
    for (int dy=0;dy<3;++dy) for (int dx=0;dx<3;++dx)
        bytes[(y+dy-1)*256+x+dx-1]=source[dy][dx];
    auto level=level_fixture::load_fixture(bytes,~std::uint64_t{},{},"im025e-light.rsc",5);
    auto lighting=std::make_shared<CombatLighting>(dir);
    level.bind_lighting(lighting);
    auto actor=level.actor(54);
    const auto fire=[&](unsigned cx,unsigned cy) {
        actor.set_position(cx*65536+32768,cy*65536+32768);
        require(level.projectiles.fire_actor(54,actor,assets.actors.projectile(7),level.start_pose()),"BF launch");
    };
    fire(x,y); // Queries observe the birth before any rendering.
    for (int dy=0;dy<3;++dy) for (int dx=0;dx<3;++dx) {
        require(level.scene_light(x+dx-1,y+dy-1)==result[dy][dx],"DOS footprint during birth frame");
        require(level.attribute(x+dx-1,y+dy-1,0)==source[dy][dx],"Raw A0 changed");
    }
    require(level.ambient_light(x,y)==8,"BA58h samples the base map");
    fire(x+1,y);
    level.prepare_lighting();
    require(level.scene_light(x+1,y)==0 && level.scene_light(x,y)==19 &&
            level.scene_light(x-1,y-1)==1 && level.scene_light(x,y-1)==19,"Newest light gates older centre");
    level.projectiles={};
    fire(x-1,y);
    level.prepare_lighting();
    require(level.scene_light(x,y)==8,"Ineligible centre");
    level.projectiles={};
    require(level.scene_light(x+1,y)==31,"Retired light restores scene");
}

void devices(const std::filesystem::path& dir) {
    PlaySession session(dir);
    Helmet helmet(dir,Viewport{});
    PlayLevel play(dir,2,{},1,1,session,helmet.shared_bank());
    auto& level=play.assets.level;
    auto& sim=play.simulation;
    woe_test::attach_hud(play, session, helmet.resources());
    play.set_dynamic_lighting(true);
    prepare_replay(CampaignReplay::explosives,session,sim,level,0);
    sim.key(SDL_SCANCODE_F4,true);
    auto& ground=level.ground_objects();
    const auto before=ground.size();
    sim.key(SDL_SCANCODE_1,true);
    sim.key(SDL_SCANCODE_U,true);
    require(ground.size()==before+1 && ground.back().id()==0x1b && level.actor(21).vitality()==255,"Deployed mine");
    for (unsigned id=0x1c;id<=0x25;++id) {
        level.sample_animations(sim.pose());
        require(ground.back().id()==id && play.assets.items.items[id].spriteBase==54+id-0x1c,"Original explosion sprite");
        require((level.actor(21).state()==4)==(id>=0x21),"Mine kills on reading 20h");
    }
    level.sample_animations(sim.pose());
    require(level.projectiles.flashes().size() == 1, "Expected one mine pulse");
    level.projectiles.advance_clock(130);
    require(level.projectiles.flashes().empty(), "Mine pulse retained");
    require(ground.size()==before && level.actor(21).vitality()==255,"Mine retires without projectile damage");
    sim.key(SDL_SCANCODE_2,true);
    sim.key(SDL_SCANCODE_U,true);
    require(ground.back().id()==0x19 && !level.device_ready(0x18),"Deployed launcher");
    for (int i=1;i<20;++i) require(!level.sample_launcher(),"Premature burst");
    const auto source=sim.pose();
    sim.relocate({0x388200,0x2b8200,0},0);
    for (unsigned ms=1;ms<=1000 && ground.back().id()==0x19;++ms)
        sim.advance(std::uint64_t(ms)*1000000);
    require(ground.back().id()==0x1a && !level.sample_launcher(),"Single launcher discharge during play");
    const auto& shots=level.projectiles.records();
    const auto fromDevice=[](const Projectile& shot){ return shot.owner==Projectiles::launcherOwner; };
    require(std::count_if(shots.begin(),shots.end(),fromDevice)==32,"DOS radial burst count");
    for (const auto& shot:shots) if (fromDevice(shot))
        require(shot.type==0x45 && shot.life==666 && shot.x==((source.x&0xffff0000u)+0x8000) &&
                shot.y==((source.y&0xffff0000u)+0x8000),"C5h record");

}

void frames(const std::filesystem::path& dir,bool metal) {
    PlaySession session(dir);
    auto assets=LevelAssets::load(dir,2,{}, {},session.lighting);
    const CameraPose eye{0x388000,0x2b8000,0};
    auto emitter=assets.level.actor(21);
    emitter.set_position(eye.x+0x10000,eye.y);
    require(assets.level.attribute(57,43,0)==38,"Animated A0 in level 002");
    session.lighting->advance(4,session.random);
    assets.apply_palette(*session.lighting,{16,0,0});
    for (int scale=1;scale<=5;++scale) {
        const Viewport view(scale);
#ifdef WOE_GPU
        std::optional<MetalFrames> gpu;
        if (metal) {
            Helmet helmet(dir,view);
            gpu.emplace(helmet);
            woe_test::require_sdl(gpu->world.resize(view.width(), view.height()));
        }
#endif
        LevelRenderer scene(assets,2,scale);
#ifdef WOE_GPU
        if (gpu) scene.initialize_gpu(gpu->device.get());
#endif
        const auto frame=[&](Shading mode = Shading::original_static) {
            auto cpu=scene.render(eye,mode).pixels;
#ifdef WOE_GPU
            if (gpu) {
                scene.render_gpu(gpu->world.colorTarget(),eye,mode);
                gpu->compare(gpu->world.colorTarget(),view.width(),view.height(),cpu);
            }
#endif
            return cpu;
        };
        const auto dark=frame();
        const auto infrared = frame(Shading::infrared);
        assets.level.projectiles.fire_actor(21,emitter,assets.actors.projectile(7),eye);
        require(dark!=frame(),"Birth frame illuminates before projectile sprite is drawn");
        require(frame(Shading::infrared) == infrared, "Projectile light leaked into infrared");
        assets.level.projectiles.presented();
        frame(Shading::infrared);
        frame();
        assets.level.projectiles={};
        require(frame()==dark,"Scene restored after removal");
        session.lighting->advance(36,session.random);
        assets.apply_palette(*session.lighting,{});
        frame();
    }
}
}
int main(int argc,char** argv) try {
    if (argc!=3) return 2;
    const bool metal = std::string_view(argv[2]) == "metal";
    TestVideo video(metal);
    if (!metal) {
        programs(argv[1]);
        scanout(argv[1]);
        footprint(argv[1]);
        devices(argv[1]);
    }
    frames(argv[1],metal);
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
