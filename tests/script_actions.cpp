#include "app/play_level.h"
#include "level_fixture.h"
#include "test_check.h"
#include "test_video.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace woe;
using level_fixture::center;
using woe_test::require;

void periodic(const std::filesystem::path& directory) {
    PlaySession session(directory);
    PlayLevel play(directory,3,{},1,1,session);
    auto& level=play.assets.level;
    level.initialize_script(level.start_pose());
    auto& variables=session.scenario->variables;
    require(variables[257]==10,"003 periodic initial countdown");
    auto& simulation=play.simulation;
    simulation.reset(0);
    simulation.advance(250000000);
    require(variables[257]==9,"003 countdown before firing");
    simulation.advance(2500000000);
    const auto& shots=level.projectiles.records();
    require(variables[257]==10 && shots.size()==2,"003 missing launcher cycle");
    require(shots[0].x==0x7e8000 && shots[0].y==0x4e8000 &&
            shots[1].x==0x7e8000 && shots[1].y==0x078000,"003 launcher positions");
    for (const auto& shot:shots)
        require(shot.owner==Projectiles::launcherOwner && shot.life==666 && shot.type==0x4a &&
                !shot.guidesToPlayer && shot.firstFrame,"003 DOS launcher records");
    simulation.advance(2516000000);
    require(shots.size()==2 && shots[0].y<0x4e8000 && shots[1].y>0x078000,"003 launcher directions");
}

void mechanisms(const std::filesystem::path& directory) {
    PlaySession session(directory);
    PlayLevel play(directory,3,{},1,1,session);
    auto& level=play.assets.level;
    auto& variables=session.scenario->variables;
    const auto sample=[&] {
        level.sample_scenario(level.start_pose(),[](std::int8_t){throw std::runtime_error("Unexpected hit");});
    };
    level.initialize_script(level.start_pose());
    variables[256]=4;
    variables[257]=1;
    sample();
    require(variables[256]==3 && variables[257]==10 &&
            level.attribute(64,89,3)==3 && level.attribute(64,89,5)==0xa8,"003 terrain cycle");
    play.change_level(6,nullptr,0);
    sample();
    require(variables[257]==15 && variables[258]==8 && level.instances().cells[88].base()==473,
            "006 cell animation");
    variables[256]=9;
    sample();
    require(level.attribute(27,110,0)==1 && level.attribute(53,102,0)==1 &&
            level.attribute(30,126,0)==1,"006 single and rectangular light");
    play.change_level(8,nullptr,0);
    level.initialize_script(level.start_pose());
    variables[265]=10;
    const auto& panel=level.panels()[3].raw;
    std::vector<std::int8_t> hits;
    level.sample_scenario(center(panel[0],panel[1]),[&](std::int8_t power){hits.push_back(power);});
    require(hits.size()==1 && hits.front()==play.assets.actors.projectile(19).power,"008 scripted damage");
    play.change_level(9,nullptr,0);
    level.update_cell(center(20,63));
    const auto& shots=level.projectiles.records();
    require(shots.size()==1 && shots.front().x==0x1d8000 && shots.front().y==0x3f8000 &&
            shots.front().type==0x45 && shots.front().life==666,"009 cell launcher");
}

void rollback(const std::filesystem::path& directory) {
    using namespace level_fixture;
    PlaySession session(directory);
    PlayLevel play(directory,3,{},1,1,session);
    Bytes decoded(0x31422);
    std::fill_n(decoded.begin()+0x29800,0x400,0xff);
    Bytes script(0x18);
    script[0]=0x18;
    script.insert(script.end(),{0x0d,0,1,0,2,0,7,0x1f,0,0,0,1,0,2,0,13,0xff});
    auto level=load_fixture(decoded,0,scenario_tail(script),"im033-script.rsc",0,session.scenario);
    session.scenario->variables[256]=11;
    level.bind_sounds(play.assets.actors,{});
    woe_test::expect_rejection<std::runtime_error>(
        [&]{level.sample_scenario(center(1,2),[](std::int8_t){});},"Invalid script action accepted");
    require(session.scenario->variables[256]==11 && level.attribute(1,2,0)==0 &&
            level.projectiles.records().empty() &&
            level.take_hud_commands().empty(),"Published aborted script");
    std::filesystem::remove("im033-script.rsc");
}

void digits(const std::filesystem::path& directory,bool metal) {
    const TestVideo video(metal);
#ifdef WOE_GPU
    std::unique_ptr<MetalFrames> gpu;
    if (metal) gpu=std::make_unique<MetalFrames>(Helmet(directory,Viewport{}));
#endif
    PlaySession session(directory);
    PlayLevel play(directory,3,{},1,1,session);
    auto& level=play.assets.level;
    auto pose=center(77,44);
    pose.heading=0x400;
    const auto before=play.scene.render(pose).pixels;
#ifdef WOE_GPU
    if (gpu) play.scene.initialize_gpu(gpu->device.get());
#endif
    level.update_use(256,true,{{},WallTarget{77,45,2},{}},pose);
    require(level.texture_patches()==std::vector<TexturePatch>{{183,17,23,1,184}},"003 first digit");
    const auto after=play.scene.render(pose).pixels;
    auto expected=LevelAssets::load(directory,3);
    auto& dest=expected.textures.at(183).value().indices;
    const auto& source=expected.textures.at(184).value().indices;
    for (unsigned j=0;j<16;++j)
        for (unsigned k=0;k<16;++k)
            dest[(46-j)*64+23+k]=source[0x7c0-j*64+k];
    require(after!=before && after==LevelRenderer(expected,1).render(pose).pixels,"003 displayed digit");
#ifdef WOE_GPU
    if (gpu) {
        play.scene.render_gpu(gpu->world.colorTarget(),pose);
        gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,after);
    }
#endif
    play.change_level(3,nullptr,0);
    require(play.scene.render(pose).pixels==before,"003 digit leaked across loads");
}
}

int main(int argc,char** argv) try {
    if (argc!=2 && !(argc==3 && std::string_view(argv[2])=="metal")) return 2;
    if (argc==2) {
        periodic(argv[1]);
        mechanisms(argv[1]);
        rollback(argv[1]);
    }
    digits(argv[1],argc==3);
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
