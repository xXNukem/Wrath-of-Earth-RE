#include "test_check.h"
#include "reference_digest.h"
#include "test_video.h"
#include "app/campaign_replay.h"
#include "play_fixture.h"
#include "app/play_level.h"
#include "render/first_person_weapon.h"
#include "render/hud_canvas.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;

// Fingerprints of all four VGA planes over 320x180, cleared to FEh in DOSBox-X.
void compare_dos(const std::vector<std::uint32_t>& plane,std::uint64_t expected,const std::string& sample) {
    woe_test::Digest hash;
    require(plane.size() >= 320 * 180, "Incomplete DOS plane");
    for (unsigned i = 0; i < 320 * 180; ++i)
        hash.sample(plane[i] == 256 ? 254 : plane[i]);
    if (hash.value != expected) throw std::runtime_error("DOS pixel mismatch: "+sample);
}

void infrared_input(const std::filesystem::path& dir, Helmet& helmet) {
    for (const auto name : {"005-weapons","005-salvo"}) {
        PlaySession run(dir);
        PlayLevel play(dir,5,{},1,1,run,helmet.shared_bank());
        auto& sim = play.simulation;
        auto& hud = woe_test::attach_hud(play,run,helmet.resources());
        prepare_replay(campaign_replay(name),run,sim,play.assets.level,0);
        sim.key(SDL_SCANCODE_F8,true);
        require(run.weapons.flash_ticks(), "Replay F8 did not trigger");
        sim.advance(32000000);
        sim.key(SDL_SCANCODE_F8,false);
        require(sim.elapsed_ticks() == 8 && !run.player.infrared_active(), "Replay F8 enabled infrared");
        const auto& shades = play.assets.shade_tables;
        hud.state.shades = &shades;
        const auto pieces = [&] { return first_person_weapon(helmet.resources(),hud.state,8); };
        const auto normal = pieces();
        require(run.player.request_infrared_toggle(), "Infrared entry");
        run.player.begin_view();
        const auto thermal = pieces();
        for (std::size_t i = 0; i < thermal.size(); ++i) {
            if (thermal[i].piece)
                require(thermal[i].translation == shades.translation(i == 1 ? 31 : 24),
                        "Infrared first-person translation");
        }
        require(thermal[1].piece && run.player.request_infrared_toggle(), "Missing flash or shutdown");
        run.player.begin_view();
        require(pieces() == normal, "First-person translation not restored");
    }
}

void check_placement(const HudResources& hud,const HudReadouts& state,unsigned light,
                     const WeaponPieces& original) {
    for (int width:{320,384,428,560}) for (bool frame:{true,false}) {
        const auto pieces=first_person_weapon(hud,state,light,width,frame);
        for (std::size_t n=0;n<pieces.size();++n) {
            const auto& p=pieces[n];
            const auto& source=original[n];
            require(p.piece==source.piece && p.mirrored==source.mirrored &&
                    p.translation==source.translation && p.scaleX==1 && p.scaleY==1,
                    "Weapon art or native aspect changed");
            if (!p.piece) continue;
            const auto bounds=p.bounds();
            if (frame) {
                require(p.y==source.y,"Framed animation height");
            } else if (n>=2 || p.piece==&hud.bank.pieces[47]) {
                require(bounds.y+bounds.height>=240 && bounds.y<240,"Detached wrist");
                require(bounds.x>=110 && bounds.x+bounds.width<=width-72,"Wrist covers instrument");
                if (p.piece==&hud.bank.pieces[28])
                    require(p.y-207==source.y-134,"Lost vertical hand displacement");
            } else if (!n) {
                const int recoil=state.weapons->flash_ticks() ? 20 : 0;
                require(bounds.y>50 && (source.x<160 ? bounds.x==-recoil :
                        bounds.x+bounds.width==width+recoil),"Detached side mount");
            }
        }
        if (pieces[1].piece) {
            require(pieces[1].x-pieces[0].x==original[1].x-original[0].x &&
                    pieces[1].y-pieces[0].y==original[1].y-original[0].y,"Detached flare");
        }
    }
}

void verify(const std::filesystem::path& dir,int scale,bool metal) {
    const Viewport view(scale);
    Helmet helmet(dir,view);
    if (scale == 1 && !metal) infrared_input(dir,helmet);
    const auto& h=helmet.resources();
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
#endif
    PlaySession session(dir);
    PlayLevel play(dir,5,{},1,scale,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& hud = woe_test::attach_hud(play, session, h);
    using woe_test::tap;
    tap(sim, SDL_SCANCODE_F2);
    tap(sim, SDL_SCANCODE_F8);
    require(!session.weapons.flash_ticks(),"Test trigger leaked into normal play");
    prepare_replay(CampaignReplay::weapons,session,sim,play.assets.level,0);
    const auto here=sim.pose();
    auto pose=here;
    auto direction=play.assets.camera.direction(pose.heading);
    const auto world=play.scene.render(here).pixels;
    const auto backdrop=helmet.compose(world);
#ifdef WOE_GPU
    if (metal) {
        gpu.emplace(helmet);
        gpu->render_backdrop(play.scene, view, here);
    }
#endif
    std::array<std::uint32_t,256> indices,colors;
    for (unsigned i=0;i<256;++i) {
        indices[i]=i;
        const auto c=h.palette.dac[i];
        const auto expand=[](unsigned d){return (d<<2)|(d>>4);};
        colors[i]=(expand(c[0])<<24)|(expand(c[1])<<16)|(expand(c[2])<<8)|255;
    }
    const std::vector<std::uint32_t> empty(320*240,256);
    auto frame=empty;
    VisorPiece{&h.bank.pieces[h.frame_piece],h.frame_x,h.frame_y}.compose({0,0,320,240},indices,frame,320);
    HudInstruments instruments;
    auto annotation=empty;
    auto& s=hud.state;
    s.shades=&play.assets.shade_tables;
    {
        HudReadouts extreme;
        extreme.shades = s.shades;
        extreme.weapons = &session.weapons;
        extreme.sceneRowOffset = std::numeric_limits<int>::max();
        const auto hands = first_person_weapon(h, extreme, 0);
        require(hands[3].y == 135 + extreme.sceneRowOffset / 2, "Hand row offset overflow");
    }
    unsigned now=0;
    auto sample=[&](const std::string& name,std::uint64_t digest) {
        for (int n=0;n<40;++n) hud.advance_instruments(4,play.assets.level,pose);
        now+=160;
        auto raw=empty;
        const auto light=play.assets.level.attribute(pose.x>>16,pose.y>>16,0);
        const auto pieces=first_person_weapon(h,s,light);
        if (scale==1 && !metal) check_placement(h,s,light,pieces);
        for (const auto& p:pieces) if (p.piece) p.compose({0,0,320,240},indices,raw,320);
        compare_dos(raw,digest,name);
        if (name=="fire 6") {
            std::vector<std::uint8_t> post(320*240,254);
            for (unsigned i=0;i<post.size();++i) {
                if (raw[i]<256) post[i]=raw[i];
                if (frame[i]<256) post[i]=frame[i];
            }
            HudCanvas{{0,0,320,240},post}.text(h,h.modeLabel,0,13);
            compare_dos({post.begin(),post.end()},0xc78d96c31e877a52ULL,"after C0D4h");
        }
        auto onlyInstruments=s;
        onlyInstruments.shades=nullptr;
        instruments.update(h,play.assets.level,pose,direction,0,now,onlyInstruments,indices,empty,annotation);
        if (s.mode==HudMode::attack) {
            auto status=empty;
            for (int y=102;y<107;++y) std::copy_n(annotation.begin()+y*320+145,40,status.begin()+y*320+145);
            compare_dos(status,session.weapons.reload_ticks()?0x6c10163de7c1e38aULL:0xbe5f716e12a4fd1cULL,"arming status");
        }
        const bool used=helmet.update(play.assets.level,pose,direction,0,now,s);
        require(used==(pieces[2].piece==&h.bank.pieces[29]),"Use gesture presentation");
        const auto& pixels=helmet.compose(world);
        require(pixels.size() == backdrop.size() &&
                pixels.size() == woe_test::frame_pixel_count(helmet.width(), helmet.height()),
                "HUD composition dimensions");
        const int block=std::max(2,scale);
        for (int y=0;y<helmet.height();++y) for (int x=0;x<helmet.width();++x) {
            const int pos=y*helmet.width()+x, logical=(y/block)*320+x/block;
            auto expected=backdrop[pos];
            if (frame[logical]==256 && raw[logical]<256) expected=colors[raw[logical]];
            if (annotation[logical]<256) expected=colors[annotation[logical]];
            if (pixels[pos]!=expected) throw std::runtime_error(name+" HUD order at "+std::to_string(x)+","+std::to_string(y));
        }
#ifdef WOE_GPU
        if (gpu) gpu->compare_overlay(helmet, pixels);
#endif
    };
    constexpr std::uint64_t idle[]={0xf002c5b4bcd2ad3b,0xef824f8f01b629d0,0xb0e7f56909ec856b,0x6463fe95f6cdfa35,
                                    0x34369be4bdaf7381,0x14fa6261a3e7441c,0x8343041562cd7ef4};
    constexpr std::uint64_t fire[]={0x70af900ca6bc85b0,0xb79f846d16a23191,0x25386606a8e76552,0x3977653cd6c42d4d,
                                    0xe34a5f346e45179c,0xb759842982595fea,0x3a8edbe5a5529f18};
    auto& weapons=session.weapons;
    for (unsigned i=0;i<7;++i) {
        tap(sim, SDL_Scancode(SDL_SCANCODE_1+i));
        sample("idle "+std::to_string(i),idle[i]);
        tap(sim, SDL_SCANCODE_F8);
        sample("fire "+std::to_string(i),fire[i]);
        if (i == 1) {
            // Hold the world, DAC and clock fixed to isolate the retained visor pieces.
            const auto before = helmet.compose(world);
            for (bool infrared : {true,false}) {
                require(session.player.request_infrared_toggle(), "Visor toggle");
                session.player.begin_view();
                helmet.update(play.assets.level,pose,direction,0,now,s);
                const auto& pixels = helmet.compose(world);
                require((pixels != before) == infrared, "Stale hand or flash after mode change");
#ifdef WOE_GPU
                if (gpu) gpu->compare_overlay(helmet,pixels);
#endif
            }
        }
        if (i==0) {
            tap(sim, SDL_SCANCODE_2);
            sample("switch during condenser flash",fire[1]);
            tap(sim, SDL_SCANCODE_F1);
            sample("leave attack while firing",idle[0]);
            tap(sim, SDL_SCANCODE_F2);
            tap(sim, SDL_SCANCODE_1);
            weapons.advance(50);
            sample("70 ticks",fire[0]);
            weapons.advance(1);
            sample("69 ticks",0xf048cce350c1a775);
        } else if (i==3) {
            hud.submit({{HudOpcode::useHand}});
            sample("use",0xa65024b1714dedba);
            for (unsigned left=5;left;--left) {
                require(s.useHandFrames==left,"Use gesture must last five presented draws");
                hud.presented_use_hand();
            }
        } else if (i==5) {
            pose={0x448000,0x38000,here.heading};
            sample("shade",0x8daa7aa0df667873);
            pose=here;
        }
        if (i) {
            weapons.advance(19);
            sample("last flash tick",fire[i]);
            weapons.advance(1);
            sample("rearming",idle[i]);
        }
        weapons.advance(400);
    }
    tap(sim, SDL_SCANCODE_F1);
    s.sceneRowOffset=-3;
    sample("left step",0x50052acdeebccf3b);
    s.rightHandMoves=true;
    sample("right step",0x8e6cb1266a70f277);
}
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    return woe_test::verify_hud_scales(argv[2], [argv](int scale, bool metal) {
        verify(argv[1], scale, metal);
    });
}
