#include "app/campaign_replay.h"
#include "app/play_level.h"
#include <fstream>
#include <iostream>
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

namespace {
using namespace woe;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void tap(PlaySimulation& sim,SDL_Scancode key) { sim.key(key,true); sim.key(key,false); }

void verify(const std::filesystem::path& dir,const char* references,int scale,bool metal) {
    std::ifstream dos(references,std::ios::binary);
    const Viewport viewport(scale);
    Helmet helmet(dir,viewport);
#ifdef WOE_GPU
    // Release the scene before its Metal device.
    std::optional<MetalFrames> gpu;
#endif
    PlaySession session(dir);
    PlayLevel play(dir,5,{},1,scale,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& hud=play.hud.emplace(helmet.resources(),session.random,session.player,sim.sonar,play.assets.archive());
    sim.attach_hud(hud);
    prepare_replay(CampaignReplay::liftModule,session,sim,play.assets.level,0);
    // Keep the backdrop fixed to expose any stale or incorrectly opaque HUD pixels.
    const auto world=play.scene.render(sim.pose()).pixels;
    const auto background=helmet.compose(world);
#ifdef WOE_GPU
    if (metal) {
        gpu.emplace(helmet);
        require(gpu->world.resize(viewport.width(),viewport.height()),SDL_GetError());
        play.scene.initialize_gpu(gpu->device.get());
        play.scene.render_gpu(gpu->world.colorTarget(),sim.pose());
    }
#endif
    tap(sim,SDL_SCANCODE_F4);
    for (unsigned t=0;t<160;t+=4) hud.advance_instruments(4,play.assets.level,sim.pose());
    auto frame=[&] {
        sim.prepare_item_readouts({});
        helmet.update(play.assets.level,sim.pose(),play.assets.camera.direction(sim.pose().heading),0,160,hud.state);
        const auto& pixels=helmet.compose(world);
        std::vector<std::uint8_t> expected(320*240*4);
        require(bool(dos.read(reinterpret_cast<char*>(expected.data()),expected.size())),"Incomplete DOS frame");
        const int block=std::max(2,scale);
        for (int y=0;y<240;++y) for (int x=0;x<320;++x) {
            const auto* rgba=&expected[4*(320*y+x)];
            if (!rgba[3] && rgba[0]) continue;
            const auto ink=(std::uint32_t(rgba[0])<<24)|(rgba[1]<<16)|(rgba[2]<<8)|255;
            for (int j=0;j<block;++j) for (int i=0;i<block;++i) {
                const auto n=(block*y+j)*helmet.width()+block*x+i;
                if (pixels[n]!=(rgba[3]?ink:background[n]))
                    throw std::runtime_error("DOS inventory mismatch at "+std::to_string(x)+","+std::to_string(y));
            }
        }
#ifdef WOE_GPU
        if (gpu) {
            require(helmet.compose(gpu->overlay,gpu->world.colorTarget(),gpu->screen.colorTarget()),SDL_GetError());
            gpu->compare(gpu->screen.colorTarget(),helmet.width(),helmet.height(),pixels);
        }
#endif
    };
    auto click=[&](int x,int y) {
        sim.pointer(x-160,y-120);
        sim.button(2);
        sim.button(130);
        sim.pointer(160-x,120-y);
    };
    tap(sim,SDL_SCANCODE_P);
    frame();
    click(24,41);
    frame();
    click(152,39);
    click(180,92);
    require(!session.inventory.count(13),"DROP button failed");
    // Match the controlled DOS slot at 529Bh; use the live action for each charge.
    const auto moduleCell=sim.pose();
    sim.relocate(play.assets.level.start_pose(),0);
    session.inventory.insert(0x2d);
    frame();
    click(276,116);
    require(session.inventory.slots()[0]==0x36,"USE press/release consumed the wrong charge");
    frame();
    tap(sim,SDL_SCANCODE_U);
    frame();
    tap(sim,SDL_SCANCODE_U);
    frame();
    session.inventory.insert(0x2d);
    sim.relocate(moduleCell,0);
    click(152,53);
    frame();
    require(dos.peek()==std::char_traits<char>::eof(),"Unexpected extra DOS frames");
}
}
int main(int argc,char** argv) try {
    if (argc!=4) return 2;
    const bool metal=std::string(argv[3])=="metal";
    if (metal && !SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    for (int scale=1;scale<=5;++scale) verify(argv[1],argv[2],scale,metal);
    if (metal) SDL_Quit();
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
