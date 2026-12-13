#include "test_check.h"
#include "player/weapon_state.h"
#include "player/player_state.h"
#include "resources/game_random.h"
#include "resources/item_catalog.h"
#include "resources/rsc_archive.h"

#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <iterator>

namespace {
using namespace woe;
using woe_test::require;

void check_catalog(const WeaponCatalog& catalog) {
    struct Reference {
        const char* name;
        unsigned reload, range, power, life, cost, sight;
    };
    constexpr Reference dos[] = {
        {"ATMOSPHERIC CONDENSER GUN", 120, 100, 1, 166, 0, 0},
        {"IONIC PARTICLE GUN", 200, 300, 3, 500, 0x3ff, 0},
        {"RAPID IONIC PARTICLE GUN", 80, 300, 3, 500, 0x5ff, 0},
        {"TRACKING PLASMA GUN", 200, 400, 12, 666, 0x7ff, 2},
        {"DROP TO LAUNCH MISSILE", 320, 1000, 24, 1666, 0xfff, 0},
        {"SHORT RANGE MISSILE", 320, 1000, 30, 1666, 0xfff, 4},
        {"MULTIPLE SMART WARHEAD", 400, 1000, 30, 1666, 0x3fff, 0},
    };
    require(catalog.size() == std::size(dos), "Original catalog length");
    for (unsigned i = 0; i < catalog.size(); ++i) {
        const auto& entry = catalog[i];
        const auto& expected = dos[i];
        require(entry.name == expected.name && entry.range == expected.range &&
                entry.relativePower == expected.power && entry.reloadTicks == expected.reload &&
                entry.displayed_reload() == expected.reload / 4 && entry.cost == expected.cost &&
                entry.projectileType == 0xb8 + i && entry.lifetime == expected.life &&
                entry.sightSelector == expected.sight, "Original weapon catalog");
    }
    require(catalog[3].guidance==WeaponGuidance::trackingSight && catalog[5].guidance==WeaponGuidance::homing &&
            catalog[6].ammunitionLabel=="1-4 MISSILES","F3 guidance and multiple-warhead caption");
}

void verify(const std::filesystem::path& directory) {
    const auto exe=directory/"WOE.EXE";
    RscArchive archive(directory/"WOE.RSC");
    const auto items=ItemCatalog::load(archive,exe);
    WeaponState weapons(exe);
    PlayerState player(exe);
    using Supply=WeaponSupply;
    const auto charge=[&](Supply s){ return weapons.charge(s,player); };
    check_catalog(weapons.catalog);
    require(!weapons.selected() && !weapons.reload_ticks() && charge(Supply::battery)==0xffff &&
            !charge(Supply::plasma) && !charge(Supply::rockets) && !charge(Supply::homing),"DOS initial state");
    require(!weapons.collect_ammo(items.items[13]),"Manual item credited as ammunition");
    std::array<std::uint8_t,1024> bytes{};
    bytes.fill(0x71);
    GameRandom rng(bytes,1023);
    const auto consume=[&](unsigned locks=0,unsigned records=4) {
        return weapons.consume_for_attack(true,locks,records,player,rng);
    };
    require(!weapons.consume_for_attack(false,0,4,player,rng) && consume()==1 && rng.position()==1023,
            "Free condenser and attack mode gate");
    weapons.select(1);
    weapons.advance(119);
    require(!consume() && weapons.reload_ticks()==1 && rng.position()==1023,"Cooldown survives selection");
    weapons.advance(1);
    require(consume()==1 && charge(Supply::battery)==0xfc00 && weapons.reload_ticks()==200,"DOS ionic debit");
    weapons.advance(201);
    weapons.select(2);
    require(consume()==1 && charge(Supply::battery)==0xf601 && weapons.reload_ticks()==80,"DOS rapid ionic debit");
    weapons.advance(80);
    for (const auto id:{0,2,3}) require(weapons.collect_ammo(items.items[id]),"Original ammunition pickup");
    weapons.select(3);
    require(consume()==1 && charge(Supply::plasma)==0x3801 && weapons.reload_ticks()==200,"DOS plasma debit");
    weapons.advance(200);
    weapons.select(4);
    require(consume()==1 && charge(Supply::rockets)==0x3001 && weapons.reload_ticks()==320,"DOS rocket debit");
    weapons.advance(320);
    for (int i=0;i<3;++i) require(weapons.collect_ammo(items.items[3]),"Homing refill");
    require(charge(Supply::homing)==0xffff && !weapons.collect_ammo(items.items[3]),"FFFF saturation");
    weapons.select(5);
    player.condition(SuitSystem::radar)=0x4000;
    const auto pos=rng.position();
    require(!consume(1) && rng.position()==pos,"Offline radar precedes random check");
    player.condition(SuitSystem::radar)=0x4001;
    require(!consume() && rng.position()==pos+1 && !consume(1,0) && !weapons.reload_ticks() &&
            charge(Supply::homing)==0xffff,"Missing lock or capacity");
    require(consume(1)==1 && charge(Supply::homing)==0xf000 && weapons.reload_ticks()==320,"DOS single lock");
    weapons.advance(320);
    weapons.select(6);
    require(consume(4)==4 && charge(Supply::homing)==0xb004 && weapons.reload_ticks()==400,"DOS four locks");
    weapons.advance(400);
    require(consume(3,2)==2 && charge(Supply::homing)==0x9006,"Only allocated records cost ammunition");
    weapons.advance(400);
    weapons.select(1);
    player.condition(SuitSystem::battery)=0x3ff;
    player.condition(SuitSystem::weapons)=0x70ff;
    require(!consume() && weapons.selected()==1,"Suit random check precedes fallback");
    player.condition(SuitSystem::weapons)=0x7100;
    require(!consume() && weapons.selected()==0 && charge(Supply::battery)==0x3ff &&
            !weapons.reload_ticks(),"Exact charge selects preceding weapon");

    WeaponState partial(exe);
    partial.collect_ammo(items.items[3]);
    partial.select(5);
    require(partial.consume_for_attack(true,1,1,player,rng)==1,"First homing debit");
    partial.advance(320);
    partial.select(6);
    require(partial.consume_for_attack(true,1,1,player,rng)==0 && partial.selected()==5 &&
            partial.charge(Supply::homing,player)==0x3001,"Multi requires more than 3FFF even for one lock");
}
}
int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    verify(argv[1]);
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
