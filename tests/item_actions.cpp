#include "test_check.h"
#include "test_video.h"
#include "app/campaign_replay.h"
#include "play_fixture.h"
#include "app/play_level.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>

namespace {
using namespace woe;
using woe_test::require;
using woe_test::tap;

void verify_armament(const std::filesystem::path& dir,Helmet& helmet) {
    PlaySession session(dir);
    PlayLevel play(dir,0,{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& weapons=session.weapons;
    const auto& ground=play.assets.level.ground_objects();
    const auto visit=[&](unsigned x,unsigned y) {
        sim.relocate({(x<<16)+0x8000,(y<<16)+0x8000,0},0);
        sim.advance(16000000); // Four PIT ticks.
    };
    const auto initial=ground.size();
    const auto slots=session.inventory.slots();
    visit(47,52);
    visit(47,52);
    visit(1,116);
    require(ground.size()==initial-2 && weapons.charge(WeaponSupply::plasma,session.player)==0x4000 &&
            weapons.charge(WeaponSupply::rockets,session.player)==0x4000,"000 automatic ammunition pickup");
    for (unsigned i=0;i<4;++i) weapons.collect_ammo(play.assets.items.items[3]);
    visit(29,102);
    require(ground.size()==initial-2 && session.inventory.slots()==slots,"Full reserve or inventory slots");
    weapons.select(3);
    require(weapons.consume_for_attack(true,0,1,session.player,session.random)==1,"Plasma debit");
    play.change_level(5,&helmet);
    require(weapons.selected()==3 && weapons.reload_ticks()==200 &&
            weapons.charge(WeaponSupply::plasma,session.player)==0x3801 &&
            weapons.charge(WeaponSupply::homing,session.player)==0xffff,"Armament across level load");
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    visit(92,114);
    require(weapons.reload_ticks()==196,"Simulation PIT did not advance weapon cooldown");
    tap(sim,SDL_SCANCODE_F2);
    tap(sim,SDL_SCANCODE_7);
    require(weapons.selected()==6,"Attack selection");
    tap(sim,SDL_SCANCODE_F3);
    sim.key(SDL_SCANCODE_TAB,true);
    tap(sim,SDL_SCANCODE_UP);
    require(weapons.selected()==0,"Weapon setup wraps forwards");
    tap(sim,SDL_SCANCODE_DOWN);
    sim.key(SDL_SCANCODE_TAB,false);
    require(weapons.selected()==6,"Weapon setup wraps backwards");
    for (unsigned i=0;i<7;++i) {
        sim.pointer(24-(*hud.state.cursor)[0],int(27+14*i)-(*hud.state.cursor)[1]);
        sim.button(2);
        require(weapons.selected()==i,"Original F3 selection area");
    }
    tap(sim,SDL_SCANCODE_F4);
    tap(sim,SDL_SCANCODE_2);
    require(weapons.selected()==6 && session.inventory.selected()==1,"Inventory selection changed weapon");
}

void verify_consumables(PlayLevel& play, PlaySession& session, Helmet& helmet) {
    auto& sim = play.simulation;
    auto& level = play.assets.level;
    auto& ground = level.ground_objects();
    auto& inventory = session.inventory;
    play.change_level(9,&helmet);
    auto& player=session.player;
    const auto advance=[&](CameraPose pose) { sim.relocate(pose,0); sim.advance(16000000); };
    const CameraPose firstKit{0x4c8000,0x188000,0}, secondKit{0x5e8000,0x118000,0};
    const auto size=ground.size();
    prepare_replay(CampaignReplay::mediPack,session,sim,level,0);
    sim.key(SDL_SCANCODE_UP,true);
    for (unsigned ms=16; ms<2000 && player.health==0x4200; ms+=16) sim.advance(ms*1000000ull);
    sim.key(SDL_SCANCODE_UP,false);
    require(player.health==0x8200 && ground.size()==size-1,"Manual medi-pack replay approach");
    play.change_level(9,&helmet);
    player.health=0xffff;
    advance(firstKit);
    require(ground.size()==size && player.health==0xffff,"Full health consumed kit");
    player.health=0x4200;
    advance(firstKit);
    require(player.health==0x8200 && ground.size()==size-1,"DOS first medi-pack");
    advance(firstKit);
    require(player.health==0x8200 && ground.size()==size-1,"Double consumption");
    player.health=0xe000;
    advance(secondKit);
    require(player.health==0xffff && ground.size()==size-2,"DOS saturation");
    prepare_replay(CampaignReplay::artifact,session,sim,level,0);
    tap(sim,SDL_SCANCODE_P);
    tap(sim,SDL_SCANCODE_F4);
    tap(sim,SDL_SCANCODE_1);
    player.health=0x4321;
    for (unsigned next : {0x36,0x37,0xff}) {
        player.condition(SuitSystem::shield)=0x1234;
        tap(sim,SDL_SCANCODE_U);
        require(inventory.slots()[0]==next && player.condition(SuitSystem::shield)==0xffff &&
                session.weapons.charge(WeaponSupply::plasma,player)==0xffff &&
                player.health==0x4321,"DOS artifact charges and suit restoration");
    }
    require(inventory.insert(0x17),"Seed ECM");
    for (unsigned energy : {0xe000,0x4000}) {
        player.condition(SuitSystem::battery)=energy;
        tap(sim,SDL_SCANCODE_U);
        require(player.condition(SuitSystem::battery)==std::uint16_t(energy-0xc000) &&
                player.ecm_intervals()==0x80 && inventory.slots()[0]==0x17,"ECM energy branches");
    }
    const auto cell = firstKit;
    ground={{{0x01,76,24}}};
    player.restore_suit();
    advance(cell);
    require(ground.size()==1,"Unneeded energy pack");
    player.condition(SuitSystem::shield)=0x4000;
    advance(cell);
    require(ground.empty() && player.condition(SuitSystem::shield)==0xffff,"Energy overflow repairs suit");
    ground={{{13,76,24}},{{5,76,24}}};
    player.health=0x4200;
    advance(cell);
    require(player.health==0x4200,"Automatic pickup skipped earlier admitted item");
    tap(sim,SDL_SCANCODE_P);
    advance(cell);
    require(ground.empty() && player.health==0x8200,"Manual and automatic items in same cell");
}

void verify_dispenser(PlayLevel& play, const Inventory& inventory, Helmet& helmet, const HudSession& hud) {
    auto& sim = play.simulation;
    auto& level = play.assets.level;
    const auto& ground = level.ground_objects();
    play.change_level(1,&helmet);
    sim.relocate({0x598000,0x218000,0},0); // Original +0Ch handler at the first module dispenser.
    UseTargets dispenser;
    dispenser.wall=WallTarget{89,33,3};
    sim.prepare_item_readouts({});
    require(!hud.state.pickupHint,"Dispenser outside pointer target");
    sim.prepare_item_readouts(dispenser);
    require(!hud.state.groundItem && hud.state.pickupHint,"Script supplied dispenser prompt");
    const auto modules=inventory.count(13);
    const auto groundCount=ground.size();
    tap(sim,SDL_SCANCODE_P);
    tap(sim,SDL_SCANCODE_P);
    sim.prepare_item_readouts(dispenser);
    require(!hud.state.pickupHint,"Spent dispenser prompt");
    require(inventory.count(13)==modules+1 && ground.size()==groundCount &&
            level.attribute(89,33,3)!=0x51,"Scripted grant repeated or altered floor");
}

void verify(const std::filesystem::path& dir, bool metal) {
    Helmet helmet(dir,Viewport{});
    verify_armament(dir,helmet);
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(helmet);
#endif
    PlaySession session(dir);
    PlayLevel play(dir,5,{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& level=play.assets.level;
    auto& inventory=session.inventory;
    auto& ground=level.ground_objects();
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    prepare_replay(CampaignReplay::liftModule,session,sim,level,0);
    const CameraPose view{0x5c8000,0x738000,0xc00};
#ifdef WOE_GPU
    if (gpu) play.scene.initialize_gpu(gpu->device.get());
#endif
    const auto frame=[&] {
        const auto pixels=play.scene.render(view).pixels;
#ifdef WOE_GPU
        if (gpu) {
            play.scene.render_gpu(gpu->world.colorTarget(),view);
            gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,pixels);
        }
#endif
        return pixels;
    };
    sim.prepare_item_readouts({});
    require(hud.state.groundItem==13 && hud.state.pickupHint,"Module name and pickup prompt");
    const auto before=frame();
    require(ground.size()==135,"005 initial floor");
    tap(sim,SDL_SCANCODE_P);
    const auto after=frame();
    require(ground.size()==134 && inventory.slots()[0]==13 && before!=after,"DOS lift module or its sprite");
    tap(sim,SDL_SCANCODE_P);
    require(ground.size()==134 && inventory.count(13)==1,"Repeated pickup");
    tap(sim,SDL_SCANCODE_F4);
    for (unsigned i=0;i<Inventory::capacity;++i) {
        const auto cursor=*hud.state.cursor;
        sim.pointer(24-cursor[0],int(27+14*i)-cursor[1]);
        sim.button(2);
        require(inventory.selected()==i,"Inventory row hit testing");
    }
    sim.pointer(0,-1);
    sim.button(2);
    require(inventory.selected()==9,"Gap between rows");
    sim.key(SDL_SCANCODE_TAB,true);
    tap(sim,SDL_SCANCODE_UP);
    require(inventory.selected()==0,"Tab and up wrap to the first slot");
    tap(sim,SDL_SCANCODE_DOWN);
    require(inventory.selected()==9,"Tab and down wrap to the last slot");
    sim.key(SDL_SCANCODE_TAB,false);
    sim.pointer(160-(*hud.state.cursor)[0],120-(*hud.state.cursor)[1]);
    tap(sim,SDL_SCANCODE_1);
    tap(sim,SDL_SCANCODE_U);
    require(inventory.count(13)==1,"Use outside the module socket");
    tap(sim,SDL_SCANCODE_D);
    require(ground.size()==135 && ground.back().raw==std::array<std::uint8_t,3>{13,92,114} &&
            inventory.count(13)==0 && frame()==before,"DOS discard, position and sprite restoration");
    tap(sim,SDL_SCANCODE_D);
    require(ground.size()==135,"Empty discard");
    for (unsigned i=0;i<Inventory::capacity;++i) require(inventory.insert(13),"Fill duplicate");
    tap(sim,SDL_SCANCODE_P);
    require(inventory.count(13)==10 && ground.size()==135,"Full pickup changed state");
    sim.prepare_item_readouts({});
    require(hud.state.groundItem==13 && !hud.state.pickupHint,"Full slots must leave only the floor name");
    inventory.clear(3);
    sim.pointer(136,44); // Original common pickup area, outside the visor movement region.
    sim.button(2);
    sim.button(130);
    require(inventory.slots()[3]==13 && ground.size()==134,"First vacant slot");
    tap(sim,SDL_SCANCODE_4);
    sim.relocate(view,0);
    tap(sim,SDL_SCANCODE_D);
    require(inventory.slots()[3]==Inventory::empty && ground.back().raw==std::array<std::uint8_t,3>{13,92,115},
            "Discard at new player cell");
    for (unsigned i=0;i<Inventory::capacity;++i) inventory.clear(i);
    verify_consumables(play, session, helmet);
    verify_dispenser(play, session.inventory, helmet, hud);
}
}
int main(int argc,char** argv) try {
    if (argc<2) return 2;
    const bool metal=argc==3;
    TestVideo video(metal);
    verify(argv[1],metal);
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
