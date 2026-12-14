#include "app/video_settings.h"
#include "app/play_level.h"
#include "render/helmet.h"
#include "render/sprites/sprite_raster.h"

#include "play_fixture.h"
#include "test_check.h"
#include "test_video.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <vortex/core/graphics/indexed_palette.h>
#include <vortex/render/first_person/raycast/grid_traversal.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;

void modes() {
    VideoSettings options;
    constexpr vortex::DisplayExtent monitor{2560,1440};
    require(options.modes(monitor,monitor)==std::vector<int>({1,2,3,4,5,6,0}),"Physical resolution list");
    for (int n=1;n<=5;++n) {
        options.scale=n;
        const auto view=options.projection(monitor,monitor);
        require(!view.tables && view.width()==256*n && view.height()==164*n,"Lost DOS grid");
    }
    options.scale=0;
    options.aspect=3;
    const auto retina=options.projection({1512,982},{3024,1964});
    require(retina.width()>=3016 && retina.width()<=3024 && retina.canvasRows*retina.scale<=1964,
            "MAX did not fit the Retina display");
    require(std::abs(retina.magnification()-1)<.01,"MAX changed focal length");
    options.aspect=1;
    options.scale=3;
    options.fov=120;
    const auto wide=options.projection(monitor,monitor);
    require(wide.focal==74 && wide.columns>=426 && wide.width()>3*320,"Wide-angle projection");
    require(wide.tables->offsets.front()>780 && wide.tables->offsets[wide.columns/2]==0,
            "Wide field did not extend the rays");
    require(wide.tables->skyRows[wide.rows-240]!=wide.tables->skyRows[wide.rows-220],
            "Sky clamped across the top of the visor");
}

void helmet_art(Helmet& helmet) {
    // The test world uses values which cannot be opaque DAC colours.
    const auto& hud=helmet.resources();
    const auto& h4=hud.helmet.indices;
    require(std::count(h4.begin(),h4.end(),0)==0,"H4 key collision");
    const auto& frame=hud.bank.pieces[hud.frame_piece].indices;
    require(std::count(frame.begin(),frame.end(),0)==0,"Frame key collision");
    const auto colors=vortex::palette::pack(hud.palette.dac,vortex::ChannelEncoding::upperSixBits);
    constexpr std::uint32_t empty=0x12345600;
    helmet.configure(Viewport{});
    const auto classic=helmet.compose(std::vector<std::uint32_t>(scene_width*scene_height,empty));
    HudPage page;
    page.screen=4;
    helmet.present(page);
    const auto full=*helmet.full_page();
    helmet.present({});
    for (int width:{320,384,428,560}) {
        for (bool on:{true,false}) {
            const auto view=Viewport::expanded(width,240,1,0,on);
            helmet.configure(view);
            std::vector<std::uint32_t> world(view.width()*view.height());
            for (std::size_t i=0;i<world.size();++i) world[i]=std::uint32_t(i<<8);
            const auto& output=helmet.compose(world);
            unsigned ink=0;
            for (int y=0;y<240;++y) for (int x=0;x<width;++x) {
                const auto at=y*width+x;
                const auto background=world[at+width*(view.height()-240)];
                auto expected=background;
                if (on) {
                    const int source=(x*((320<<16)/width))>>16;
                    const auto pixel=classic[y*2*640+source*2];
                    if (pixel!=empty) expected=pixel;
                } else {
                    const int source=x<114 ? x : x-(width-320);
                    // Independent inventory. Reject bulbs, trim, opaque holes,
                    // stray panel pixels and the old wrist occluder anywhere.
                    if (x<114 || x>=width-24) {
                        const auto index=h4[y*320+source];
                        if ((y>=183 || source<12 || source>=308) && index>=1 && index<=15) {
                            expected=colors[index];
                            ++ink;
                        }
                    }
                }
                require(output[at]==expected,"Helmet coverage or world sampling mismatch");
            }
            if (!on) require(ink==1721,"Incomplete H4 instrument ink");
            helmet.present(page);
            require(*helmet.full_page()==full,"Helmet setting changed a full-screen H4 page");
            helmet.present({});
        }
    }
}

void controls(Helmet& helmet,const Level& level,HudSession& hud,CameraPose pose,ColumnRay forward) {
    for (int width:{320,384,428,560}) for (bool on:{true,false}) {
        const auto view=Viewport::expanded(width,240,1,0,on);
        helmet.configure(view);
        const std::vector<std::uint32_t> world(width*view.height(),0);
        hud.select(HudMode::search);
        const auto click=[&](int x,int y,int expected) {
            hud.show_cursor(true);
            hud.move(x-(*hud.state.cursor)[0],y-(*hud.state.cursor)[1]);
            require(hud.state.cursor==HudPoint{x,y},"Unexpected cursor bounds");
            hud.show_cursor(false);
            helmet.update(level,pose,forward,0,0,hud.state);
            const auto before=helmet.compose(world);
            hud.show_cursor(true);
            helmet.update(level,pose,forward,0,0,hud.state);
            const auto& after=helmet.compose(world);
            int changed=0;
            for (int i=0;i<width*240;++i) if (after[i]!=before[i]) {
                require(std::abs(i%width-expected)<=9 && std::abs(i/width-y)<=8,"Cursor away from button");
                ++changed;
            }
            require(changed>0,"Invisible instrument cursor");
            hud.button(2,pose);
            hud.button(130,pose);
        };
        click(8,8,on ? width*8/320 : 8);
        require(hud.state.mode==HudMode::attack,"Next mode button");
        click(8,23,on ? width*8/320 : 8);
        require(hud.state.mode==HudMode::search,"Previous mode button");
        click(312,30,on ? width*312/320 : width-8);
        require(hud.state.brightness==75,"Lower contrast button");
        click(312,8,on ? width*312/320 : width-8);
        require(hud.state.brightness==100,"Raise contrast button");
        click(8,45,on ? width*8/320 : 8);
        require(hud.state.compact,"Compact button");
        click(8,45,on ? width*8/320 : 8);
        require(!hud.state.compact,"Restore button");
        unsigned toggles=0;
        hud.requestInfrared=[&toggles]{++toggles;};
        click(312,44,on ? width*312/320 : width-8);
        hud.requestInfrared={};
        require(toggles==1,"Infrared button release");
        click(308,188,on ? width*308/320 : width-12);
        hud.select(HudMode::inventory);
        click(24,30,(width-320)/2+24);
        hud.select(HudMode::automap);
        click(52,81,(width-320)/2+52);
        require(hud.state.mapMarks[0].has_value(),"Centred automap button");
        hud.map_action(HudAction::clear,pose);
    }
}

// Level 000, looking parallel to the continuous south face of row 14.
// The player is 7/16 of a cell from the wall. The forward distance of
// an off-axis intersection can be much smaller than that clearance.
constexpr CameraPose besideWall{0x4a8000,0x0f7000,0};

void near_walls(LevelRenderer& scene) {
    constexpr vortex::DisplayExtent monitor{1440,900};
    VideoSettings options;
    options.scale=2;
    unsigned closeViews=0;
    for (int aspect:{0,1,2,3}) for (bool frame:{true,false}) {
        options.aspect=aspect;
        options.helmetFrame=frame;
        for (int fov:{0,60,65,70,75,80,85,90,95,100,105,110,115,120}) {
            options.fov=fov;
            const auto view=options.projection(monitor,monitor);
            scene.configure(view);
            const auto image=scene.render(besideWall);
            const auto& edge=image.hits.back();
            require(edge.y==14 && edge.depth>0,"Missing near wall");
            if (!view.tables) continue;
            if (edge.depth<scene_near_depth) ++closeViews;
            // Last physical ray is anchored at the last logical column.
            const double expected=0x7000*double(view.focal)/(view.columns*0.5-1);
            require(std::abs(edge.depth-expected)<expected*.005,"Side ray forward depth");
            int previous=0;
            for (const auto& hit:image.hits) {
                if (hit.y!=14 || !hit.kind) continue;
                require(hit.depth>0 && hit.scale==std::int64_t(view.numerator)*view.scale/hit.depth,
                        "Side wall stopped growing below the DOS depth limit");
                // The openings farther along this row also expose end faces.
                if (hit.face==vortex::gridMinX) {
                    require(hit.depth==hit.x*65536-int(besideWall.x),"Front wall depth changed");
                    continue;
                }
                require(hit.face==vortex::gridMaxY,"Unexpected side wall face");
                // Facing +X, forward depth also gives the X coordinate
                // along this mirrored 64-texel face, modulo one cell.
                const auto along=(besideWall.x+hit.depth)&0xffffu;
                require(hit.column==63-int(along>>10),"Texture phase jumped on side wall");
                require(hit.scale>=previous,"Reversed wall perspective");
                previous=hit.scale;
            }
        }
    }
    require(closeViews>0,"Near-wall regression did not reach short forward depths");
}

void sprite_cutoff(LevelRenderer& scene) {
    // A wall-size correction must not pull previously culled sprites into view.
    vortex::sprites::Bank bank;
    vortex::sprites::Image image;
    image.texture.width=image.texture.height=64;
    image.indices.resize(4096,0x20);
    bank.images.push_back(image);
    std::vector<WorldSprite> objects;
    const SpriteBatch batch{bank,objects};
    scene.configure(Viewport::expanded(856,480,2,120,false));
    const auto render=[&] { return scene.render(besideWall,Shading::unshaded,&batch).pixels; };
    const auto empty=render();
    objects.push_back({int(besideWall.x)+0x4000,int(besideWall.y),0,0,{},{},false,{}});
    require(render()==empty,"Sprite near rejection changed");
    objects[0].x+=0x2000;
    require(render()!=empty,"Visible sprite disappeared");
}

void views(const std::filesystem::path& directory,bool metal) {
    PlaySession session(directory);
    Helmet helmet(directory,Viewport(5));
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(helmet);
#else
    (void)metal;
#endif
    helmet_art(helmet);
    PlayLevel play(directory,0,{},2,1,session,helmet.shared_bank());
    auto& scene=play.scene;
    auto& hud=woe_test::attach_hud(play,session,helmet.resources());
    const auto& camera=play.assets.camera;
    const auto pose=play.simulation.pose();
    const auto forward=camera.direction(pose.heading);
    const auto original=camera.rays(pose);
    const auto dos=scene.render();
    const auto target=scene.door_target();
    const auto contacts=scene.sight_candidates().size();
    hud.state.shades=&play.assets.shade_tables;
#ifdef WOE_GPU
    if (gpu) scene.initialize_gpu(gpu->device.get());
#endif
    VideoSettings settings;
    constexpr vortex::DisplayExtent monitor{1440,900};
    std::uint64_t time=0;
    for (int aspect:{0,1,2,3}) {
        settings.aspect=aspect;
        settings.scale=aspect==3 ? 0 : aspect==0 ? 1 : aspect==1 ? 3 : 2;
        settings.fov=aspect==1 ? 120 : aspect==2 ? 60 : 0;
        for (bool frame:{true,false}) {
            settings.helmetFrame=frame;
            auto view=settings.projection(monitor,monitor);
            scene.configure(view);
            helmet.configure(view);
            if (view.tables && !settings.fov && view.canvasRows==240) {
                const auto rays=camera.rays(pose,camera.calibrate(view,play.assets.planes));
                for (int i=0;i<scene_width;++i)
                    require(rays[i+(view.columns-scene_width)/2].heading==original[i].heading,"Central DOS ray changed");
            }
            const auto shading=aspect==2 ? Shading::infrared : Shading::original_static;
            const auto pixels=scene.render(pose,shading).pixels;
            require(scene.door_target()==target && scene.sight_candidates().size()==contacts,
                    "Display altered gameplay targeting");
            if (!view.tables) require(pixels==dos.pixels,"Classic scene changed");
#ifdef WOE_GPU
            if (gpu) {
                woe_test::require_sdl(gpu->world.resize(view.width(),view.height()));
                woe_test::require_sdl(gpu->screen.resize(helmet.width(),helmet.height()));
                scene.render_gpu(gpu->world.colorTarget(),pose,shading);
                gpu->compare(gpu->world.colorTarget(),view.width(),view.height(),pixels);
            }
#endif
            const auto index=[&](int x,int y) {
                const int scale=helmet.height()/240;
                return std::size_t(y*scale)*helmet.width()+helmet.width()/2+(x-160)*scale;
            };
            for (int mode=0;mode<7;++mode) {
                hud.select(static_cast<HudMode>(mode));
                for (int tick=0;tick<32;++tick) hud.advance_instruments(4,play.assets.level,pose);
                time+=128;
                helmet.update(play.assets.level,pose,forward,0,time,hud.state);
                require(hud.state.mode==static_cast<HudMode>(mode),"Inactive HUD mode");
                const auto& screen=helmet.compose(pixels);
                require(screen.size()==std::size_t(helmet.width())*helmet.height(),"HUD extent");
                if (!frame && aspect==0) {
                    const auto visible=[&](int left,int right) {
                        unsigned changed=0;
                        for (int y=207;y<240;++y)
                            for (int x=left;x<right;++x)
                                changed+=screen[index(x,y)]!=pixels[index(x,y+62)];
                        return changed;
                    };
                    if (!mode) require(visible(110,170)>100 && visible(188,248)>100,"Missing lowered hands");
                    const auto sample=[&](int x,int y){return pixels[index(x,y)+std::size_t(62)*320];};
                    require(screen[index(155,1)]==sample(155,1) && screen[index(14,60)]==sample(14,60),
                            "Helmet obstructs exposed world");
                    require(screen[index(4,6)]!=sample(4,6) && screen[index(309,8)]!=sample(309,8) &&
                            screen[index(6,217)]!=sample(6,217),"H4 controls lost");
                }
#ifdef WOE_GPU
                if (gpu) gpu->compare_overlay(helmet,screen);
#endif
            }
            std::cout << helmet.width() << 'x' << helmet.height() << " frame=" << frame << " 7 HUD modes\n";
        }
    }
    HudSession pointer(helmet.resources(),session.random,session.player,play.simulation.sonar,play.assets.archive());
    controls(helmet,play.assets.level,pointer,pose,forward);
    near_walls(scene);
    sprite_cutoff(scene);
    scene.configure(Viewport{});
    require(scene.render().pixels==dos.pixels,"Classic restoration");
}
}

int main(int argc,char** argv) try {
    const bool metal=argc==3 && std::string_view(argv[2])=="--metal";
    if (argc!=2 && !metal) return 2;
    const TestVideo video(metal);
    modes();
    views(argv[1],metal);
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
