#include "test_check.h"
#include "test_video.h"
#include "app/campaign_replay.h"
#include "play_fixture.h"
#include "app/play_level.h"
#include "resources/sound.h"
#include "world/actor_decision.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
void crc_byte(std::uint32_t& value,std::uint8_t byte) {
    value^=byte;
    for (int bit=0;bit<8;++bit) value=(value>>1)^((value&1)?0xedb88320:0);
}
const std::vector<std::uint32_t> dosDefeatPages{
    0xc5e76f41,0x9d009aa2,0x4a7ec04e,0xdb783a98,0x90692a21,
    0x22f556e5,0xd0e9eb8a,0x8b0882de,0x67e65289,0xa2bdbdd8
};
std::uint32_t page_crc(const std::vector<std::uint32_t>& image) {
    std::uint32_t value=0xffffffff;
    for (auto pixel:image)
        for (auto shift:{24,16,8}) crc_byte(value,pixel>>shift);
    return ~value;
}
std::uint32_t crc(const CampaignStrip& strip) {
    std::uint32_t value=0xffffffff;
    for (unsigned y=0;y<240;++y) for (unsigned x=0;x<320;++x) {
        crc_byte(value,strip.indices()[320*((y+strip.first_row())%240)+x]);
    }
    return ~value;
}
void strips(RscArchive& archive) {
    // Four empty VGA planes, then the palette marker and the four-byte repeat offset.
    CampaignStrip empty(std::vector<std::uint8_t>(13, 0xff), false, {});
    require(empty.next() && !empty.palette_changed() && !empty.next(), "Empty movie frame");
    CampaignStrip truncated(std::vector<std::uint8_t>(12, 0xff), false, {});
    woe_test::expect_rejection<std::runtime_error>(
        [&] { truncated.next(); }, "Repeat offset consumed as a palette marker");

    struct Reference { const char* name; unsigned count; std::uint32_t first,seventeenth,last; };
    for (const auto& r:std::initializer_list<Reference>{
        {"A3",34,0x27f14819,0x30c906f3,0x27f14819},{"A4",236,0x5cbfcae4,0xa87a772f,0xb8836a2d},
        {"A9",44,0x58a66016,0x3ca2286e,0xf1b786ec},{"A8",60,0x5c83fbcc,0x367f72e4,0xa3db72aa},
        {"ENDGAME.BIN",686,0x5d1cb85a,0x4481329a,0x35b9ef0c},{"CREDITS.BIN",2354,0x35b9ef0c,0x56a8e159,0x35b9ef0c}}) {
        CampaignStrip strip(archive.read(r.name),r.name[0]!='A',{});
        unsigned count=0;
        while (strip.next()) {
            ++count;
            if (count==1) require(crc(strip)==r.first,"First indexed frame");
            if (count==17) require(crc(strip)==r.seventeenth,"Delta or scroll frame");
        }
        require(count==r.count && crc(strip)==r.last && !strip.next(),"End of campaign resource");
    }
}
void check_page_lifetime(RscArchive& archive, const DefeatGraphics& original) {
    // The animation must outlive a temporary source directory.
    DefeatPage page(archive, DefeatGraphics(original));
    std::vector<std::uint32_t> pixels(page.indices.size());
    for (unsigned frame = 0; frame < dosDefeatPages.size(); ++frame) {
        if (frame) page.draw_frame(frame - 1);
        for (std::size_t i = 0; i < pixels.size(); ++i) pixels[i] = page.colors[page.indices[i]];
        require(page_crc(pixels) == dosDefeatPages[frame], "Independent DE frame directory");
    }
}
void gates(const std::filesystem::path& dir) {
    PlaySession session(dir);
    auto assets=LevelAssets::load(dir,11,session.scenario);
    const auto arrival=assets.level.start_pose();
    assets.level.initialize_script(arrival);
    const ActorStep step{arrival,4,1,false,assets.actors,session.random,session.actorHeadingRandom};
    for (unsigned id=8;id<=11;++id) {
        auto& world=assets.level;
        const auto& target=world.actor(id);
        const CameraPose origin{unsigned(target.x()-0x7800),unsigned(target.y()),0};
        require(target.vitality()==100 && target.state4_limit()==0,"00B original destructible");
        for (unsigned hp=100;hp;--hp) {
            require(world.projectiles.fire(session.weapons,session.player,session.random,assets.camera,origin,{}),
                    "00B ordinary player launch");
            world.projectiles.advance(world,2,origin);
            require(target.vitality()==hp-1,"00B projectile collision");
            const auto reload=session.weapons.reload_ticks();
            world.projectiles.advance(world,reload-2,origin);
            session.weapons.advance(reload);

        }
        require(target.state()==4 && world.occupied(target.x(),target.y()),"00B lethal impact before dispatch");
        world.update_periodic(64,arrival);
        require(world.take_hud_commands().empty(),"00B gate accepts only completed deaths");
        world.update_actor(id,step);
        require(target.state()==5 && !world.occupied(target.x(),target.y()),"00B zero-length destruction");
        world.update_periodic(64,arrival);
        const auto commands=world.take_hud_commands();
        if (id!=11) require(commands.empty(),"Premature 00B ending");
        else require(commands.size()>=2 && commands.front().op==HudOpcode::movie &&
                     commands.front().args[0]==0x3841 && commands.back().op==HudOpcode::finish,
                     "Four real deaths start A8 and campaign victory");
    }
    auto mine=LevelAssets::load(dir,3,session.scenario);
    const auto pose=mine.level.start_pose();
    mine.level.initialize_script(pose);
    mine.level.take_hud_commands();
    for (unsigned blocked:{7,509,510}) {
        auto& v=session.scenario->variables;
        v[7]=blocked==7 ? 15 : 16;
        v[509]=blocked==509;
        v[510]=blocked==510;
        mine.level.update_periodic(64,pose);
        for (const auto& cmd:mine.level.take_hud_commands())
            require(cmd.op!=HudOpcode::whiteFlash && cmd.op!=HudOpcode::finish,"Premature 003 ending");
    }
}
void combat(const std::filesystem::path& dir,CampaignReplay replay,bool metal) {
    PlaySession session(dir);
    Helmet helmet(dir,Viewport{});
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(helmet);
#endif
    PlayLevel play(dir,replay_level(replay),{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& level=play.assets.level;
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    std::uint64_t now=0;
    prepare_replay(replay,session,sim,level,now);
    bool struck=false;
    level.onAttackHit=[&](const AttackHit& hit) {
        if (hit.kind==AttackHitKind::player && hit.owner==54 && hit.attack==0x3f) struck=true;
    };
    for (unsigned f=0;f<250 && !struck;++f) sim.advance(now+=15620000);
    require(struck && hud.state.mode==HudMode::attack && hud.state.player==&session.player,"005 live BFh and HUD");
    require(session.player.display_flash()==Rgb{16,0,0},"18BEh samples the hit before the decay");
    const auto pose=sim.pose();
    auto& assets=play.assets;
    helmet.update(level,pose,assets.camera.direction(pose.heading),0,sim.elapsed_ticks(),hud.state);
    auto world=play.scene.render(pose).pixels;
    auto previous=helmet.compose(world);
    require(assets.set_flash(session.player.display_flash()) &&
            helmet.set_contrast(hud.state,assets.palette,assets.planes.colors),"Upload of hit DAC");
    world=play.scene.render(pose).pixels;
    auto lit=helmet.compose(world);
    // DOS 005, 18D6h: DAC[0] is red, but this 640x480 scanout contains no index-zero samples.
    require(previous==lit,"No whole-screen tint on BFh impact");
    require(assets.planes.colors[0]==0x410000ff && !assets.set_flash(session.player.display_flash()),
            "Persistent DAC[0] for indexed world and HUD composition");
#ifdef WOE_GPU
    if (gpu) {
        play.scene.initialize_gpu(gpu->device.get());
        play.scene.render_gpu(gpu->world.colorTarget(),pose);
        gpu->compare_overlay(helmet, lit);
    }
#endif
    if (replay==CampaignReplay::suitHit) {
        require(session.player.health==0xffff && session.player.condition(SuitSystem::shield)<0xffff &&
                !sim.game_result(),"Intact suit absorbs BFh");
        sim.key(SDL_SCANCODE_F5,true);
        require(hud.state.mode==HudMode::systems,"Live suit inspection");
        for (unsigned f=0;f<2500 && hud.state.controller()==InstrumentStatus::healthy &&
             hud.state.radar()==InstrumentStatus::healthy && !sim.game_result();++f)
            sim.advance(now+=15620000);
        require(!session.player.dead() && (hud.state.controller()!=InstrumentStatus::healthy ||
                hud.state.radar()!=InstrumentStatus::healthy),"Repeated enemy attacks impair live HUD instruments");
        return;
    }
    require(session.player.dead() && sim.game_result()==2 && sim.modal(),"Lethal BFh starts WO/DE");
    const auto ticks=sim.elapsed_ticks();
    const auto general=session.random.position(), heading=session.actorHeadingRandom.position();
    const auto selection=session.weapons.selected();
    const auto count=level.projectiles.records().size();
    unsigned samples=0;
    std::vector<std::uint32_t> pages;
    bool black=false;
    unsigned toBlack=0,toPage=0;
    for (unsigned f=0;f<2400 && sim.modal();++f) {
        auto& c=hud.campaign;
        if (c.frame_pending()) {
            helmet.present(hud.page,&c);
            const auto& pixels=helmet.compose(world);
            if (!c.has_image()) {
                require(c.transform() && !black,"Exit fade uses the frozen combat scene");
                const auto red=(*c.transform())[0][255]>>26;
                constexpr unsigned ramp[]={63,61,59,56,54,51,49,46,44,41,39,36,34,31,28,26,23,21,18,16,13,11,8,6,3};
                require(samples<25 && red==ramp[samples++],"DOS exit DAC ramp");
            } else if (!c.transform()) {
                if (std::all_of(pixels.begin(),pixels.end(),[](auto p){return p==255;})) {
                    if (!black) toBlack=f;
                    black=true;
                } else {
                    require(black,"Black before WO/DE");
                    if (pages.empty()) toPage=f;
                    pages.push_back(page_crc(c.image()));
                }
            }
#ifdef WOE_GPU
            if (gpu) gpu->compare_overlay(helmet, pixels);
#endif
        }
        c.presented();
        if (!f) {
            sim.key(SDL_SCANCODE_W,true); sim.key(SDL_SCANCODE_LCTRL,true);
            sim.key(SDL_SCANCODE_7,true); sim.button(2); sim.pointer(10,10);
        }
        sim.advance(now+=15620000);
    }
    // DOS 005: IRQ 1 -> 103 -> 206 -> 314. Each display period here is about four PIT ticks.
    require(toBlack>=25 && toBlack<=28 && toPage>=76 && toPage<=81,"Combat exit, black wait and reveal timing");
    require(!sim.modal() && samples==25 && pages==dosDefeatPages,
            "Combat uses all DOS WO/DE pages");
    require(sim.elapsed_ticks()==ticks && sim.pose().x==pose.x && sim.pose().y==pose.y &&
            !sim.movement().longitudinal_speed() && level.projectiles.records().size()==count &&
            session.weapons.selected()==selection && session.random.position()==general &&
            session.actorHeadingRandom.position()==heading,"Frozen controls, simulation and RNG through defeat");
}
void run(const std::filesystem::path& dir,CampaignReplay replay,bool skip,bool metal,std::istream* dosPages=nullptr) {
    PlaySession session(dir);
    Helmet helmet(dir,Viewport{});
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(helmet);
#endif
    PlayLevel play(dir,replay_level(replay),{},1,1,session);
    if (replay == CampaignReplay::alternate003 && !skip)
        check_page_lifetime(play.assets.archive(), helmet.resources().defeat);
    auto& sim=play.simulation;
    std::vector<unsigned> music;
    sim.attach_audio({}, [&](MusicCue cue, unsigned number) {
        music.push_back(cue == MusicCue::title ? 0xffffu : number);
    });
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    auto& level=play.assets.level;
    std::uint64_t now=0;
    sim.reset(now);
    session.player.health=0xa000;
    prepare_replay(replay,session,sim,level,now);
    auto world=play.scene.render().pixels;
#ifdef WOE_GPU
    if (gpu) {
        play.scene.initialize_gpu(gpu->device.get());
        play.scene.render_gpu(gpu->world.colorTarget());
    }
#endif
    std::vector<std::string> movies;
    unsigned portraits=0,steps=0;
    bool hadPortrait=false,sawWhite=false,presentedBlack=false;
    std::vector<unsigned> flash;
    std::vector<std::uint32_t> defeatFrames;
    unsigned firstBlack=0,firstDefeat=0;
    for (;steps<18000;++steps) {
        // A slow display must still present every DAC step of 2Ah.
        now+=skip && replay==CampaignReplay::alternate003 ? 91000000 : 15620000;
        sim.advance(now);
        if (sim.ready_to_load()) {
            require(level.number()==3 && level.requested_level()==4,"Unexpected campaign destination");
            play.change_level(4,&helmet);
            now=SDL_GetTicksNS();
            world=play.scene.render().pixels;
#ifdef WOE_GPU
            if (gpu) play.scene.render_gpu(gpu->world.colorTarget());
#endif
        }
        if (hud.campaign.active() && !sim.game_result() && level.number() != 4)
            require(music.size() == 1, "Music restarted during outgoing presentation or credits");
        if (hud.campaign.active() && !hud.campaign.resource_name().empty() &&
            (movies.empty() || movies.back()!=hud.campaign.resource_name()))
            movies.push_back(hud.campaign.resource_name());
        if (hud.page.screen==9 && hud.page.portrait && !hadPortrait) ++portraits;
        hadPortrait=hud.page.screen==9 && hud.page.portrait.has_value();
        if (hud.page.portrait) require(*hud.page.portrait==5,"H9 speaker bank");
        if (skip && !hud.campaign.frame_pending() && ((hud.campaign.active() && steps%37==0) || hadPortrait))
            sim.key(SDL_SCANCODE_SPACE,true);
        const auto* lut=hud.campaign.transform();
        if (lut && (*lut)[0][0]==0xff000000 && (*lut)[0][255]==0xff000000) sawWhite=true;
        const bool pending=hud.campaign.frame_pending();
        bool defeatPage=false;
        if (pending && replay==CampaignReplay::alternate003) {
            if (!sim.game_result()) {
                require(session.player.health==0xa000,"Health changed before 29h(2)");
                if (lut) flash.push_back((*lut)[0][0]>>26);
                else {
                    const auto& page=hud.campaign.image();
                    require(std::all_of(page.begin(),page.end(),[](auto p){return p==255;}),"Black endpoint");
                    presentedBlack=true;
                }
            } else {
                require(presentedBlack && session.player.health==0 && hud.campaign.has_image(),"Health at 1D5Ch");
                if (!firstBlack) firstBlack=steps;
                if (!lut && hud.campaign.active() && steps!=firstBlack) {
                    if (!firstDefeat) firstDefeat=steps;
                    defeatFrames.push_back(page_crc(hud.campaign.image()));
                    defeatPage=true;
                }
            }
        }
        if (!(steps%239) || pending || hadPortrait) {
            helmet.present(hud.page,&hud.campaign);
            if (defeatPage && dosPages) {
                const auto& pixels=helmet.compose(world);
                std::vector<std::uint8_t> rgb(3*pixels.size());
                require(bool(dosPages->read(reinterpret_cast<char*>(rgb.data()),rgb.size())),"Incomplete DOS scanout");
                for (std::size_t i=0;i<pixels.size();++i) {
                    if ((pixels[i]>>8)!=((unsigned(rgb[3*i])<<16)|(unsigned(rgb[3*i+1])<<8)|rgb[3*i+2]))
                        throw std::runtime_error("DOS defeat frame "+std::to_string(defeatFrames.size()-1)+
                            " differs at "+std::to_string(i%helmet.width())+","+std::to_string(i/helmet.width()));
                }
            }
#ifdef WOE_GPU
            if (gpu && (!hadPortrait || !(steps%239))) {
                gpu->draw_overlay(helmet);
                gpu->compare(gpu->screen.colorTarget(),helmet.width(),helmet.height(),helmet.compose(world));
            }
#endif
        }
        hud.campaign.presented();
        if ((sim.game_result() && !hud.modal()) || (level.number()==4 && !hud.modal())) break;
    }
    std::cout<<"Replay "<<int(replay)<<" steps "<<steps<<" level "<<level.number()<<" result "<<sim.game_result().value_or(99)
             <<" page "<<hud.page.screen<<" portraits "<<portraits<<" resources";
    for (const auto& name:movies) std::cout<<" "<<name;
    std::cout<<"\n";
    require(steps<18000,"Sequence failed to finish");
    const unsigned destination = replay == CampaignReplay::exit003 ? 4 : 0xffff;
    require(music == std::vector<unsigned>{replay_level(replay),destination}, "Campaign music sequence");
    if (replay==CampaignReplay::exit003) {
        require(level.number()==4 && !sim.game_result() && hud.page.screen<0 && portraits==2,"H9 pages and restoration");
        require(movies==std::vector<std::string>{"A3","A4","A9"},"003 movie order");
        Helmet clean(dir,Viewport{});
        helmet.present(hud.page,&hud.campaign);
        const auto pose=sim.pose();
        for (auto* view:{&helmet,&clean})
            view->update(level,pose,play.assets.camera.direction(pose.heading),sim.stride_phase(),sim.elapsed_ticks(),hud.state);
        require(helmet.compose(world)==clean.compose(world),"H4 pixels after the H9 briefing");
    } else if (replay==CampaignReplay::alternate003) {
        require(sim.game_result()==2 && !session.player.health && sawWhite && movies.empty(),"003 alternate result");
        const std::vector<unsigned> white={0,2,4,7,9,12,14,17,19,22,24,27,29,32,35,37,40,42,45,47,50,52,55,57,60};
        auto expected=white;
        for (auto dac:white) expected.push_back(63-dac);
        require(flash==expected,"Skipped DOS fade step");
        if (!skip) {
            require(defeatFrames==dosDefeatPages,
                    "WO/DE pages differ from DOS VGA");
            require(firstDefeat-firstBlack>=75 && firstDefeat-firstBlack<=82,"Defeat lead-in duration");
            require(steps-firstDefeat>=334 && steps-firstDefeat<=343,"Nine frames, 1025-tick wait and final fade");
        }
    } else {
        require(sim.game_result()==1 && session.player.health==0xffff,"Campaign victory");
        require(movies==std::vector<std::string>{"A8","ENDGAME.BIN","CREDITS.BIN"},"Final resource order");
    }
    if (skip) require(steps<1000,"Presentation key did not shorten playback");
    if (!skip && replay==CampaignReplay::exit003)
        require(steps>4450 && steps<4470,"003/004 movie and briefing timing");
    if (!skip && replay==CampaignReplay::finale00b)
        require(steps>4650 && steps<4900,"Movie and scroll timing");
}
}
int main(int argc,char** argv) try {
    if (argc<2 || argc>4) return 2;
    const bool metal=argc>=3 && std::string_view(argv[2])=="--metal";
    TestVideo video(metal);
    if (argc==4) {
        std::ifstream references(argv[3],std::ios::binary);
        run(argv[1],CampaignReplay::alternate003,false,metal,&references);
        require(references.peek()==std::char_traits<char>::eof(),"Unexpected extra DOS frames");
    } else {
        woe::RscArchive archive(std::filesystem::path(argv[1])/"WOE.RSC");
        strips(archive);
        gates(argv[1]);
        combat(argv[1],CampaignReplay::suitHit,metal);
        combat(argv[1],CampaignReplay::suitDefeat,metal);
        for (auto replay:{CampaignReplay::exit003,CampaignReplay::alternate003,CampaignReplay::finale00b})
            run(argv[1],replay,false,metal);
        run(argv[1],CampaignReplay::exit003,true,metal);
        run(argv[1],CampaignReplay::alternate003,true,metal);
        run(argv[1],CampaignReplay::finale00b,true,metal);
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
