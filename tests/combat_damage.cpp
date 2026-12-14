#include "test_check.h"
#include "level_fixture.h"
#include "geometry/camera.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "resources/actor_catalog.h"
#include "resources/game_random.h"
#include "resources/texture_library.h"

#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>

namespace {
using namespace woe;
using System=SuitSystem;
using woe_test::require;

void suit(const std::filesystem::path& dir,const ActorCatalog& catalog) {
    const auto exe=dir/"WOE.EXE", rsc=dir/"WOE.RSC";
    GameRandom general(rsc);
    Inventory slots;
    PlayerState player(exe);
    const auto bf=catalog.projectile(7).power;
    player.take_hit(bf,general,slots);
    require(player.condition(System::shield)==0xe7ff && player.condition(System::weapons)==0xcfff &&
          player.health==0xffff && player.combat_flash()==16 && general.position()==3,"BFh on intact suit");
    player.update(64,8,0x80,general);
    require(player.display_flash()==std::array<std::uint8_t,3>{16,0,0} && player.combat_flash()==14 && general.position()==3,"64 PIT combat flash decay");

    PlayerState fatalBolt(exe);
    fatalBolt.health=0x0601;
    fatalBolt.condition(System::shield)=fatalBolt.condition(System::bioSupport)=0;
    Inventory ecm;
    ecm.insert(0x17);
    GameRandom fatalDraws(rsc);
    require(fatalBolt.take_hit(bf,fatalDraws,ecm)==1 && fatalBolt.dead() &&
          fatalBolt.condition(System::weapons)==0xcfff && !fatalBolt.condition(System::shield) &&
          fatalBolt.combat_flash()==16 && fatalDraws.position()==4,"005 fatal BFh at F1F9h");

    PlayerState exposed(exe);
    general=GameRandom(rsc);
    exposed.health=0x0601;
    exposed.condition(System::shield)=exposed.condition(System::bioSupport)=0;
    slots.insert(0x17);
    const auto contact=catalog.contact_argument(catalog.profile(0,0xe8).contact_class());
    require(exposed.take_hit(catalog.projectile(contact).power,general,slots)==1,"Lost ECM notification");
    require(exposed.dead() && exposed.condition(System::weapons)==0x9fff &&
          slots.slots()[0]==Inventory::empty && general.position()==4,"Fatal Rad-out contact and ECM loss");

    // Equality at the post-hit shield gate, then damage bio support before the health test.
    std::array<std::uint8_t,1024> draws{0xfd,6,0xfc,0x1a,0x19};
    GameRandom ordered(draws,1023);
    PlayerState easy(exe,0);
    slots.insert(0x17); slots.insert(0x17); slots.select(1);
    easy.take_hit(1,ordered,slots);
    require(easy.condition(System::shield)==0xfdff && easy.condition(System::bioSupport)==0xfbff &&
          easy.health==0xfeff && slots.slots()[0]==0x17 && slots.slots()[1]==Inventory::empty &&
          slots.selected()==1 && ordered.position()==4,"Shield equality, damaged support and per-slot ECM draws");
    easy.damageSuppressed=true;
    easy.take_hit(bf,ordered,slots);
    require(ordered.position()==4 && easy.condition(System::shield)==0xfdff &&
          easy.combat_flash()==16 && slots.count(0x17)==1,"Suppressed hit consumes nothing");

    Inventory empty;
    GameRandom zeros({},1023);
    PlayerState hard(exe,3);
    hard.condition(System::bioSupport)=0;
    hard.take_hit(24,zeros,empty);
    require(hard.condition(System::shield)==0x7fff && hard.health==0xffff && zeros.position()==1,
          "16-bit shift and doubled loss wrap; shield gate skips retries");
    hard.condition(System::shield)=0;
    hard.take_hit(1,zeros,empty);
    require(hard.health==0xf7ff && zeros.position()==13,"Ten rejected system draws then health");
}

void actors(const Level& original,const CameraProjection& camera,const std::filesystem::path& dir,
            const ItemCatalog& items) {
    auto decoded=original.decoded();
    constexpr unsigned header=0x29c06;
    const auto first=0x29c18u+decoded[header]+(unsigned(decoded[header+1])<<8);
    decoded[first+0x14]=100;
    const auto session=std::make_shared<ScenarioState>();
    level_fixture::Bytes script(0x18);
    script[0x0c]=0x18;
    script.insert(script.end(),{0x16,0,0,0,1,4}); // Set the real Mentor's allied flag on pickup.
    const auto fixture=[&](const level_fixture::Bytes& data) {
        return level_fixture::load_fixture(data,0x1000000,level_fixture::scenario_tail(script),
                                           "im025b-mentor.rsc",0,session);
    };
    auto level=fixture(decoded);
    const auto& mentor=level.actor(0);
    const CameraPose origin{unsigned(mentor.x()-0x7800),unsigned(mentor.y()),0};
    level.initialize_script(origin);
    PlayerState player(dir/"WOE.EXE");
    GameRandom random(dir/"WOE.RSC");
    WeaponState weapons(dir/"WOE.EXE");
    weapons.collect_ammo(items.items[0]); weapons.collect_ammo(items.items[2]);
    weapons.collect_ammo(items.items[3]); weapons.collect_ammo(items.items[3]);
    constexpr unsigned expected[]{99,97,97,88,76,70,70};
    for (unsigned i=0;i<7;++i) {
        auto trial=level;
        weapons.advance(400); weapons.select(i);
        WeaponSight sight;
        sight.update(i,weapons.catalog[i].sightSelector,{{0,128,0x50000,false}},true);
        require(trial.projectiles.fire(weapons,player,random,camera,origin,sight),"Launch from selected weapon");
        trial.projectiles.advance(trial,2,origin);
        require(trial.actor(0).vitality()==expected[i] && trial.actor(0).flags()==0x41 &&
              trial.actor(0).attack_selector()==0x8a && trial.actor(0).raw[12]==mentor.raw[12] &&
              trial.projectiles.records().at(0).impact,"Ordinary projectile damage and alert");
    }

    // SUB/JLE uses signed operands, even if the resulting byte crosses 7Fh.
    decoded[first+0x14]=127;
    auto overflow=fixture(decoded);
    const auto catalog=ActorCatalog::load(dir/"WOE.EXE");
    const AttackHit alien{AttackHitKind::actor,17,0,0x4a,origin.x,origin.y};
    require(!overflow.report_hit(alien,catalog.projectile(18).power,{}) &&
          overflow.actor(0).vitality()==128 && overflow.actor(0).dispatch()==0,"Signed CAh power");
    require(overflow.report_hit({AttackHitKind::actor,17,0,0x38,origin.x,origin.y},1,{}) &&
          overflow.actor(0).vitality()==127 && overflow.actor(0).dispatch()==4,"Signed lethal comparison");

    for (unsigned carried:{0x84,0xfe,0xff}) {
        decoded[first+0x13]=carried;
        decoded[first+0x14]=1;
        auto victim=fixture(decoded);
        const auto count=victim.ground_objects().size();
        const AttackHit hit{AttackHitKind::actor,17,0,0x3f,origin.x,origin.y};
        require(victim.report_hit(hit,6,{}) && !victim.report_hit(hit,6,{}),"One lethal transition per ordinal");
        const auto& ground=victim.ground_objects();
        require(ground.size()==count+(carried<0xfe) &&
              (carried>=0xfe || ground.back().raw==std::array<std::uint8_t,3>{4,88,13}),
              "Masked drop and FEh/FFh sentinels");
    }

    auto allied=fixture(original.decoded());
    allied.item_event(ScriptEvent::pickup,0,origin);
    require(allied.actor(0).allied() && allied.actor(0).vitality()==30 && !session->variables[512],
          "Script sets affiliation");
    weapons.advance(400); weapons.select(0);
    const auto cursor=random.position();
    require(allied.projectiles.fire(weapons,player,random,camera,origin,{}),"Player B8h launch");
    allied.projectiles.advance(allied,2,origin);
    require(allied.actor(0).vitality()==123 && !allied.actor(0).allied() && allied.actor(13).allied() &&
          session->variables[512]==1 && random.position()==cursor,"Allied Mentor BL=A3h and script V[512]");

    auto next=fixture(original.decoded());
    next.initialize_script(origin);
    require(!session->variables[512],"Clear friendly-fire variable at level entry");

}
}

int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    const std::filesystem::path dir=argv[1];
    const auto catalog=ActorCatalog::load(dir/"WOE.EXE");
    RscArchive archive(dir/"WOE.RSC");
    TextureLibrary library(dir/"WOE.LIB");
    suit(dir,catalog);
    const auto camera=CameraProjection::load(archive);
    actors(Level::load(archive,0,library.size()),camera,dir,ItemCatalog::load(archive,dir/"WOE.EXE"));
    auto scenario=std::make_shared<ScenarioState>();
    auto world=Level::load(archive,2,library.size(),scenario);
    const auto& immune=world.actor(21);
    require(!world.report_hit({AttackHitKind::actor,1,21,0x3e,0,0},30,{}) && immune.vitality()==0xff &&
          immune.dispatch()==0 && (immune.attack_selector()&0x80),"Original FFh immunity and alert");

    // In 002 event +04h consumes the last accepted cell, even when the attempted axis enters the wall.
    const CameraPose origin{(21u<<16)+0xf800,(75u<<16)+0x8000,0};
    world.initialize_script(origin);
    WeaponState weapons(dir/"WOE.EXE");
    PlayerState player(dir/"WOE.EXE");
    GameRandom random(dir/"WOE.RSC");
    require(world.projectiles.fire(weapons,player,random,camera,origin,{}),"002 panel shot");
    world.projectiles.advance(world,2,origin);
    require(scenario->variables[4]==1 && scenario->variables[256]==20 && world.attribute(22,75,3)==71,
          "002 projectile event uses the shot coordinates");
} catch (const std::exception& e) {std::cerr<<e.what()<<'\n'; return 1;}
