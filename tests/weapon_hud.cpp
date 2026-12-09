#include "app/play_level.h"
#include <iostream>
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

namespace {
using namespace woe;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }

void verify(const std::filesystem::path& dir,bool metal,int scale) {
    PlaySession session(dir);
    const Viewport view(scale);
    Helmet helmet(dir,view);
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
#endif
    const auto& h=helmet.resources();
    PlayLevel play(dir,5,{},1,scale,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& level=play.assets.level;
    auto& w=session.weapons;
    auto& hud=play.hud.emplace(h,session.random,session.player,sim.sonar,play.assets.archive());
    sim.attach_hud(hud);
    CameraPose eye{0x5c8000,0x728000,0};
    sim.relocate(eye,0);
    hud.state.sceneRowOffset=0; // DOS panel probe uses equal VGA page segments.
    unsigned ticks=32;
    ColumnRay forward{0,65536,0};
    auto world=play.scene.render(eye).pixels;
#ifdef WOE_GPU
    if (metal) {
        gpu.emplace(helmet);
        require(gpu->world.resize(view.width(),view.height()),SDL_GetError());
        play.scene.initialize_gpu(gpu->device.get());
        play.scene.render_gpu(gpu->world.colorTarget(),eye);
    }
#endif
    auto tap=[&](SDL_Scancode key){sim.key(key,true);sim.key(key,false);};
    auto settle=[&](){for (int i=0;i<40;++i) hud.advance_instruments(4,level,eye);};
    auto select=[&](unsigned id){tap(SDL_Scancode(SDL_SCANCODE_1+id));};
    const std::vector<SightCandidate> candidates{{0,20,2<<16,false},{1,76,3<<16,false},
                                                {2,151,4<<16,false},{3,213,5<<16,false}};
    tap(SDL_SCANCODE_F2);
    settle();
    for (unsigned id:{0,2,3,3,3,3}) w.collect_ammo(play.assets.items.items[id]);
    for (unsigned id:{3,4,5,6}) {
        select(id);
        sim.update_sight(candidates);
        if (id==5) sim.update_sight({{0,128,2<<16,false}});
        tap(SDL_SCANCODE_LCTRL);
        require(w.reload_ticks()!=0,"Test launch did not arm reload");
        w.advance(400);
    }
    const std::vector<std::uint32_t> background(320*240,254);
    auto layer=background;
    std::array<std::uint32_t,256> indices{};
    for (unsigned i=0;i<256;++i) indices[i]=i;
    HudInstruments instruments;
    auto sample=[&](const char* name,vortex::IndexedRect r,std::uint64_t reference){
        hud.state.cursor.reset();
        instruments.update(h,level,eye,forward,0,ticks,hud.state,indices,background,layer);
        std::uint64_t hash=0xcbf29ce484222325ULL;
        for (int y=r.y;y<r.y+r.height;++y) for (int x=r.x;x<r.x+r.width;++x) {
            hash^=layer[y*320+x];
            hash*=0x100000001b3ULL;
        }
        if (hash!=reference) throw std::runtime_error(std::string("DOS instrument pixels: ")+name);
#ifdef WOE_GPU
        if (gpu) {
            auto fullHud=hud.state;
            fullHud.shades=&play.assets.shade_tables;
            helmet.update(level,eye,forward,0,ticks,fullHud);
            const auto& pixels=helmet.compose(world);
            require(helmet.compose(gpu->overlay,gpu->world.colorTarget(),gpu->screen.colorTarget()),SDL_GetError());
            gpu->compare(gpu->screen.colorTarget(),helmet.width(),helmet.height(),pixels);
        }
#endif
    };
    tap(SDL_SCANCODE_F3);
    settle();
    constexpr std::uint64_t pages[]={0x8d7b2b6580551ddc,0x8c427fa6ec724668,0x24b4c592a4478693,
        0x372e97920bd281ae,0x94efd244329b9562,0xafb1a5127fbe3fa4,0x46590d92f9397a18};
    int cursorX=160,cursorY=120;
    for (unsigned i=0;i<7;++i) {
        const auto& area=h.weaponAreas[i];
        const int x=(area.left+area.right)/2,y=(area.top+area.bottom)/2;
        hud.move(x-cursorX,y-cursorY);
        cursorX=x; cursorY=y;
        sim.button(2);
        require(w.selected()==i,"Right button selects the F3 descriptor");
        sample("F3",{24,22,276,150},pages[i]);
    }
    sim.key(SDL_SCANCODE_TAB,true);
    tap(SDL_SCANCODE_UP);
    require(w.selected()==0,"Tab+Up wraps");
    tap(SDL_SCANCODE_DOWN);
    require(w.selected()==6,"Tab+Down wraps");
    sim.key(SDL_SCANCODE_TAB,false);
    tap(SDL_SCANCODE_F2);
    settle();
    sim.update_sight({});
    sample("NO-LOCK",{110,8,97,102},0xf4a9bdc230f49e5c);
    tap(SDL_SCANCODE_RCTRL);
    require(!w.reload_ticks() && !w.flash_ticks(),"Missing target suppresses reload and flash");
    sim.update_sight(candidates);
    tap(SDL_SCANCODE_RCTRL);
    require(w.reload_ticks()==400 && w.flash_ticks()==20 && level.projectiles.records().size()==11,"Salvo synchronization");
    const vortex::IndexedRect sight{16,60,288,77};
    sample("four locks",sight,0xc5ee417e9d796a01);
    session.player.condition(SuitSystem::radar)=0x4001;
    sample("impaired radar",sight,0x3b53c0d7499b51c3);
    session.player.condition(SuitSystem::radar)=0x3fff;
    sim.update_sight(candidates);
    sample("offline radar",sight,0xe213f7f9e6efbda5);
    session.player.condition(SuitSystem::radar)=0xffff;
    select(3);
    sim.update_sight(candidates);
    sample("tracking plasma",sight,0x6dd9cb81f625ec79);
    sim.relocate(eye,0);
    select(5);
    // One 20-tick radar pulse, measured at FS:50C2 in DOS.
    sim.advance(80000000);
    sim.update_sight(candidates);
    sample("acquiring missile",sight,0x4db02e7072c095f2);
    hud.state.sceneRowOffset=-2;
    sample("moving acquisition box",sight,0x482507cdffe02b72);
    select(6);
    sim.update_sight(candidates);
    sample("moving locks",sight,0xb9536e99b1408c01);
    sim.update_sight({});
    sample("stationary empty sight",sight,0x0bced347096c3603);
    w.advance(400);
    select(1);
    auto& battery=session.player.condition(SuitSystem::battery);
    battery=0x4000;
    tap(SDL_SCANCODE_LCTRL);
    settle();
    require(battery==0x3c01 && hud.state.playback->height(0)==8 && hud.state.playback->height(3)==8 &&
            w.flash_ticks()==20 && w.reload_ticks()==200,"Ionic launch updates both gauges and starts recoil");
    w.advance(20);
    require(!w.flash_ticks() && w.reload_ticks()==180,"Recoil ends while rearming continues");
    w.advance(180);
    battery=0x03ff;
    const auto count=level.projectiles.records().size();
    tap(SDL_SCANCODE_LCTRL);
    settle();
    require(w.selected()==0 && battery==0x03ff && !w.flash_ticks() && !w.reload_ticks() &&
            level.projectiles.records().size()==count && hud.state.playback->height(0)==32,
            "Insufficient charge selects condenser without a shot");

    eye={0x88000,0x5a8000,0xb00};
    forward=play.assets.camera.direction(eye.heading);
    ticks=144;
    world=play.scene.render(eye).pixels;
#ifdef WOE_GPU
    if (gpu) play.scene.render_gpu(gpu->world.colorTarget(),eye);
#endif
    const vortex::IndexedRect radar{110,8,97,48};
    sample("sector radar",radar,0xfec86bcdc97a8baf);
    session.player.condition(SuitSystem::radar)=0x4000;
    sample("impaired sector radar",radar,0x5691a4263d59687b);
    session.player.condition(SuitSystem::radar)=0;
    sample("offline sector radar",radar,0xe88bedc94316c4e5);

}
}

int main(int argc,char** argv) try {
    if (argc!=3) return 2;
    const bool metal=std::string(argv[2])=="metal";
    if (metal && !SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    for (int scale=1;scale<=5;++scale) verify(argv[1],metal,scale);
    if (metal) SDL_Quit();
} catch (const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
