#include "test_check.h"
#include "player/player_state.h"
#include "resources/game_random.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <limits>

namespace {
using namespace woe;
using S=SuitSystem;
using Status=InstrumentStatus;
using woe_test::require;
// Set the first byte returned by 2D44h to the first supplied value.
GameRandom sequence(std::initializer_list<std::uint8_t> bytes) {
    std::array<std::uint8_t,1024> table{};
    require(bytes.size() <= table.size(), "Synthetic random sequence exceeds the DOS table");
    std::copy(bytes.begin(),bytes.end(),table.begin());
    return GameRandom(table,1023);
}
void recharge(const std::filesystem::path& exe) {
    auto random=sequence({91});
    PlayerState p(exe);
    for (unsigned i=0;i<8;++i) require(p.condition(S(i))==65535,"initial suit");
    require(p.health==65535 && !p.radiation_flash() && !p.temperature_flash(),"initial player");
    p.health = 5;
    require(p.heal(std::numeric_limits<unsigned>::max()) && p.health == 65535, "Healing must saturate");
    require(!p.heal(1), "Healing at full health");
    auto& battery=p.condition(S::battery);
    auto& shield=p.condition(S::shield);
    auto& support=p.condition(S::bioSupport);
    battery=0x1000;
    p.update(8,0,0x80,random);
    require(battery==0x1033,"DOS eight-tick recharge");
    support=0; battery=0x1000;
    p.update(8,0,0x80,random);
    require(battery==0x101a,"damaged bio support");
    support=65535; battery=0x1000;
    p.update(8,8,0x80,random);
    require(battery==0x1000,"DOS unlit cell");
    shield=0x8000; battery=65535;
    p.update(8,0,0x80,random);
    require(shield==0x80cc && battery==65535,"DOS shield recovery");
    shield=0xfffe; auto& comm=p.condition(S::communications);
    comm=1000; battery=65530;
    p.update(8,0,0x80,random);
    // 46 surplus units. Shield uses one, old battery uses two before saturation.
    require(shield==65535 && battery==65535 && comm==1172,"overflow repair order");
    support=65535; battery=0;
    p.update(65535,0,0x80,random);
    require(battery==std::uint16_t((65535u*208>>5)-1),"16-bit recharge intermediate");
    require(random.next()==91,"benign terrain consumed random bytes");
}
void environment(const std::filesystem::path& exe) {
    PlayerState p(exe);
    auto random=sequence({239,240,0,6,255,42});
    p.update(63,8,0x74,random);
    require(p.condition(S::shield)==65535 && !p.radiation_flash(),"early exposure");
    p.update(1,8,0x74,random);
    require(!p.radiation_flash(),"threshold equality");
    p.update(70,8,0x74,random);
    require(p.radiation_flash()==14 && p.condition(S::shield)==0xfdff &&
          p.condition(S::bioSupport)==0xfbff && p.health==0xfeff,"ordinary exposure");
    require(random.next()==42,"DOS order and count of random samples");
    p.update(58,8,0x7f,random);
    require(p.radiation_flash()==14,"exposure overshoot was retained");
    p.update(6,8,0xff,random);
    require(p.health==0x7eff && p.condition(S::battery)==0x7fff &&
          p.radiation_flash()==28 && p.temperature_flash()==14,"combined exposure");
    for (int i=0;i<6;++i) p.update(64,8,0xff,random);
    require(p.health==0 && p.condition(S::shield)==0 && p.condition(S::bioSupport)==0 &&
          p.radiation_flash()==61 && p.temperature_flash()==61,"saturation");
    p.update(64,8,0x70,random);
    require(p.radiation_flash()==59 && p.temperature_flash()==59,"flash decay");

    PlayerState protectedPlayer(exe);
    auto retry=sequence({255,0,0,0,0,0,0,0,0,0,0,255,83});
    protectedPlayer.update(64,8,0x54,retry); // Both hazards sample, temperature roll 83 fails.
    require(protectedPlayer.health==65535 && protectedPlayer.condition(S::shield)==0xfdff &&
          protectedPlayer.condition(S::bioSupport)==65535 && retry.next()==0,"bio support and ten retries");
}
void support_and_suppression(const std::filesystem::path& exe) {
    for (std::uint8_t roll: {127,128}) {
        PlayerState p(exe);
        p.condition(S::bioSupport)=0x8000;
        auto random=sequence({240,2,roll,17});
        p.update(64,8,0x74,random);
        require(p.health==(roll==128?0xfeff:0xffff) && p.condition(S::shield)==0xfdff &&
              p.condition(S::communications)==0xfbff && random.next()==17,"DOS bio support threshold");
    }
    PlayerState p(exe);
    p.damageSuppressed=true;
    auto random=sequence({17});
    p.update(64,8,0xff,random);
    require(p.health==65535 && p.condition(S::battery)==65535 && p.temperature_flash()==14 &&
          p.radiation_flash()==14 && random.next()==17,"suppressed losses retain both flashes");
}
void infrared(const std::filesystem::path& exe) {
    auto random = sequence({91});
    PlayerState p(exe);
    auto& condition = p.condition(S::infrared);
    auto& battery = p.condition(S::battery);
    condition = 0x8000;
    require(!p.request_infrared_toggle(), "Infrared at half condition");
    condition = 0x8001;
    battery = 0;
    require(!p.request_infrared_toggle(), "Infrared on an empty battery");
    battery = 1;
    require(p.request_infrared_toggle() && !p.infrared_active(), "Delayed infrared entry");
    p.update(64,8,0x80,random);
    require(battery == 1, "Charged pending entry");
    p.begin_view();
    require(p.infrared_active(), "Infrared entry threshold");
    condition = 0x8000;
    battery = 0xffff;
    p.update(8,0,0x80,random);
    p.begin_view();
    require(condition > 0x8000 && p.infrared_active(), "Repair precedes cutoff");
    condition = 0x8000;
    p.update(1,8,0x80,random);
    require(p.infrared_active(), "Early infrared cutoff");
    p.begin_view();
    require(!p.infrared_active(), "Damaged infrared stayed active between debits");

    for (unsigned band = 8; band <= 15; ++band) {
        PlayerState suit(exe);
        auto& charge = suit.condition(S::battery);
        suit.condition(S::infrared) = (band << 12) + 1;
        const unsigned cost = 288 - (band - 8) * 32;
        require(suit.request_infrared_toggle(), "Valid infrared band");
        suit.begin_view();
        charge = cost;
        suit.update(63,8,0x80,random);
        require(charge == cost, "Early infrared debit");
        suit.update(1,8,0x80,random);
        suit.begin_view();
        require(!charge && suit.infrared_active(), "Exact infrared debit");
        require(suit.request_infrared_toggle() && suit.request_infrared_toggle(), "Active guard on zero");
        charge = cost + 1;
        suit.update(128,8,0x80,random);
        suit.update(63,8,0x80,random);
        require(charge == 1, "Excess PIT ticks carried over");
        charge = cost - 1;
        suit.update(1,8,0x80,random);
        require(!charge && suit.infrared_active(), "Borrow clamp");
        suit.begin_view();
        require(!suit.infrared_active(), "Borrow did not disconnect");
    }
    condition = 0xffff;
    require(p.request_infrared_toggle(), "Reactivation");
    p.begin_view();
    battery = 65;
    require(p.request_infrared_toggle(), "Manual shutdown");
    p.update(64,8,0x80,random);
    p.begin_view();
    require(battery == 1 && !p.infrared_active(), "Manual exit debit");
    require(p.request_infrared_toggle(), "Activation with minimal charge");
    p.begin_view();
    p.update(64,0,0x80,random);
    p.begin_view();
    require(battery && !p.infrared_active(), "Recharge cancelled borrow shutdown");
}
void faults(const std::filesystem::path& exe) {
    PlayerState p(exe);
    for (auto v:{0x2000,0x2001,0x8000,0x8001}) {
        p.condition(S::hud)=v;
        require(p.hud_status()==(v<=0x2000?Status::offline:v<=0x8000?Status::impaired:Status::healthy),"HUD fault boundary");
    }
    for (auto v:{0x3fff,0x4000,0x7fff,0x8000,0xffff}) {
        p.condition(S::radar)=v;
        require(p.radar_status()==(v<0x4000?Status::offline:v<0x8000?Status::impaired:Status::healthy),"radar condition");
    }
}
}
int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    infrared(argv[1]);
    recharge(argv[1]); environment(argv[1]); support_and_suppression(argv[1]); faults(argv[1]);
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
