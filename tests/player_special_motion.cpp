#include "app/play_input.h"
#include "level_fixture.h"
#include "resources/texture_library.h"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
using namespace level_fixture;
void check(bool valid) {
    if (!valid) throw std::runtime_error("Special movement differs from DOS");
}
void special_motion(const std::filesystem::path& directory) {
    using namespace woe;
    RscArchive archive(directory/"WOE.RSC");
    const auto camera=CameraProjection::load(archive);
    TextureLibrary lib(directory/"WOE.LIB");
    const auto real=Level::load(archive,8,lib.size());
    const CameraPose conveyor{0x108000,0x148000,0x800};
    check(real.attribute(16,20,9)==0x0c);
    PlayerMotion west(conveyor);
    west.update({},8,real,camera);
    check(west.pose().x==conveyor.x-0x1400 && west.pose().y==conveyor.y);
    check(west.scene_row_offset()==-1 && west.stride_phase()==0);

    Bytes decoded(0x31418,0);
    std::fill_n(decoded.begin()+0x29800,0x400,0xff);
    const auto passage=[&](unsigned x,unsigned y)->std::uint8_t& {
        return decoded[0x20080+256*y+x];
    };
    for (unsigned i=0;i<4;++i) passage(33,120+i)=0x5a+i;
    passage(34,120)=0x20; // East wall.
    passage(34,121)=0x0d; // Neutral approach, then northward drift.
    Bytes script(0x18);
    script[6]=0x18;
    script.insert(script.end(),{2,0,33,0,123,0x10,0,4,5,4});
    script[0]=static_cast<std::uint8_t>(script.size());
    script.insert(script.end(),{2,0,34,0,121,0x10,0,8,4});
    auto level=load_fixture(decoded,8192,scenario_tail(script),"im020c-synthetic.rsc");
    const int dx[]={0x1400,0,-0x1400,0}, dy[]={0,0x1400,0,-0x1400};
    for (unsigned i=0;i<4;++i) {
        const CameraPose p{0x218000,((120+i)<<16)+0x8000,0x321};
        PlayerMotion motion(p);
        motion.update({},8,level,camera);
        check(motion.pose().x==p.x+dx[i] && motion.pose().y==p.y+dy[i] &&
              motion.pose().heading==p.heading && motion.stride_phase()==0 && motion.scene_row_offset()==-1);
    }
    PlayerMotion blocked({0x219800,0x788000,0});
    blocked.update({},8,level,camera);
    check(blocked.pose().x==0x219800);
    PlayerMotion crossing({0x22fe00,0x798000,0x800});
    MotionInput step;
    step.visorSpeed=1; // Reverse from heading 800h faces +X and leaves the active cell.
    crossing.update(step,8,level,camera);
    check(crossing.pose().x==0x230200 && crossing.pose().y==0x798000);
    PlayerMotion entering({0x230200,0x798000,0x800});
    step.visorSpeed=-1;
    entering.update(step,8,level,camera);
    check(entering.pose().x==0x22fe00 && entering.pose().y==0x796c00);
    PlayerMotion leaving({0x210200,0x7a8000,0x123});
    leaving.update({},8,level,camera);
    check(leaving.pose().x==0x20fe00 && leaving.pose().y==0x7a8000);
    const auto items=ItemCatalog::load(archive,directory/"WOE.EXE");
    const auto actors=ActorCatalog::load(directory/"WOE.EXE");
    PlaySession session(directory);
    PlaySimulation sim({0x208000,0x608000,0},level,camera,session,items,actors);
    sim.reset(0);
    for (auto key:{SDL_SCANCODE_UP,SDL_SCANCODE_D,SDL_SCANCODE_LEFT}) sim.key(key,true);
    sim.advance(16000000);
    check(sim.pose().heading!=0 && sim.stride_phase()!=0);
    const auto stride=sim.stride_phase();
    sim.key(SDL_SCANCODE_SPACE,true);
    sim.advance(32000000);
    // 02h centres on (33,123), cancels all three voluntary channels. Native A9
    // remains active: three northward steps for this four-tick update.
    check(sim.pose().x==0x218000 && sim.pose().y==0x7b7400 && sim.pose().heading==0x400 &&
          sim.stride_phase()==stride && !level.take_reposition());
    sim.advance(48000000);
    check(sim.pose().heading!=0x400); // Held controls are sampled again.
    sim.advance(250000000); // 64 PIT ticks since reset. Periodic 02h follows movement.
    check(sim.pose().x==0x228000 && sim.pose().y==0x798000 && sim.pose().heading==0x800);
}
}

int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    special_motion(argv[1]);
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
