#include "test_check.h"
#include "reference_digest.h"
#include "player/sonar.h"
#include "player/player_state.h"
#include "resources/game_random.h"
#include "resources/rsc_archive.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>

namespace {
using woe_test::require;
template<class Read> std::uint64_t digest(Read cell) {
    woe_test::Digest hash;
    for (unsigned y=0;y<128;++y) for (unsigned x=0;x<128;++x)
        hash.byte(cell(x, y));
    return hash.value;
}
}
int main(int argc,char** argv) try {
    using namespace woe;
    if (argc!=2) return 2;
    Sonar limits;
    limits.adjust(-9);
    require(limits.radius() == 8, "Backwards wrap beyond one radius cycle");
    limits.adjust(1);
    limits.adjust(std::numeric_limits<int>::max());
    require(limits.radius() == 8, "Large radius step");
    const std::filesystem::path dir=argv[1];
    auto assets=LevelAssets::load(dir);
    auto& level=assets.level;
    const auto pose=level.start_pose();
    PlayerState p(dir/"WOE.EXE");
    GameRandom initial(dir/"WOE.RSC");
    Sonar first;
    first.update(level,pose,p,initial,{});
    const auto map=[&]{return digest([&](auto x,auto y){return level.attribute(x,y,6);});};
    require(map()==0x2cfa8af1b7c08729ULL,"initial DOS A6");

    RscArchive archive(dir/"WOE.RSC");
    const auto bytes=archive.read("N_SETUP.DRV",0xd623,1024);
    std::array<std::uint8_t,1024> table;
    require(bytes.size() == table.size(), "Incomplete DOS random table");
    std::copy(bytes.begin(),bytes.end(),table.begin());
    GameRandom random(table,0);
    for (unsigned scale=1;scale<=5;++scale) {
        LevelRenderer scene(assets,2,scale);
        const auto& cells=scene.sonar_visibility(pose);
        const auto hash=digest([&](auto x,auto y){return cells[128*y+x];});
        if (hash!=0x7806fa2f204f3254ULL) std::cerr<<scale<<"x visibility "<<cells.count()<<" "<<std::hex<<hash<<'\n';
        require(hash==0x7806fa2f204f3254ULL,"DOS A7 visibility");
    }
    LevelRenderer scene(assets,1);
    auto visibility=[&](CameraPose view)->const SonarCells& { return scene.sonar_visibility(view); };
    auto& battery=p.condition(SuitSystem::battery);
    auto& hud=p.condition(SuitSystem::hud);
    p.condition(SuitSystem::radar)=0x8000;
    Sonar sonar;
    sonar.adjust(1); sonar.adjust(1);
    sonar.request(); battery=0x3100;
    hud=0x8000;
    sonar.update(level,pose,p,random,{}); // Request remains queued while impaired.
    require(battery==0x3100 && map()==0x2cfa8af1b7c08729ULL,"impaired sonar");
    hud=0xffff;
    sonar.update(level,pose,p,random,visibility);
    require(!battery && sonar.radius()==3 && map()==0x8688789685a2773dULL,"DOS sonar and local A6");
    require(random.next()==table[371],"DOS random cursor");
    const auto version=level.exploration_revision();
    battery=0x2fff; sonar.request(); sonar.update(level,pose,p,random,{});
    battery=0x3000; sonar.update(level,pose,p,random,{});
    require(battery==0x3000 && version==level.exploration_revision(),"unfunded ping must be consumed");
    for (const auto funds:{0x7f,0x80,0x100}) {
        Sonar local; local.adjust(1);local.adjust(1);
        battery=funds; local.update(level,pose,p,random,{});
        require(battery==(funds==0x7f?0x7f:0) && local.radius()==(funds==0x7f?1:funds==0x80?2:3),"DOS radius fallback");
    }
    p.condition(SuitSystem::radar)=0;
    const auto beforeBlind=level.exploration_revision();
    Sonar blind; blind.request(); battery=0x3000;
    GameRandom unseen(table,0);
    blind.update(level,pose,p,unseen,visibility);
    require(!battery && level.exploration_revision()==beforeBlind && unseen.next()==table[331],
            "zero radar still consumes charge and one roll per eligible cell");
    Sonar edge;
    GameRandom corner(table,0);
    edge.update(level,{0x8000,0x8000,0},p,corner,{});
    require(corner.next()==table[5],"local sweep clips unsigned DOS coordinates before sampling");
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
