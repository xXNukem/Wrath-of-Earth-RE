#include "player/player_state.h"
#include "resources/dos_data.h"
#include "player/inventory.h"
#include "resources/game_random.h"
#include "resources/sound.h"

#include <vortex/core/rational_time.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace woe {
namespace {
constexpr unsigned full=0xffff;
void subtract(std::uint16_t& value,unsigned loss) {
    value-=std::min<unsigned>(value,loss);
}

void increase_flash(std::uint8_t& flash) {
    flash = static_cast<std::uint8_t>(std::min(63, flash + 16));
}

void decay_flash(std::uint8_t& flash) {
    flash -= std::min<std::uint8_t>(2, flash);
}
}

PlayerState::PlayerState(const std::filesystem::path& path,std::uint8_t difficulty)
    : difficulty_(difficulty) {
    systems_.fill(full);
    std::ifstream exe(path,std::ios::binary);
    const auto read=[&](unsigned offset,auto& bytes) {
        exe.seekg(dos_data::fs_base + offset);
        if (!exe.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
            throw std::runtime_error("Incomplete WOE.EXE player environment tables");
    };
    read(0x1f56,radiation_.threshold);
    read(0x1f66,temperature_.threshold);
    read(0x1f76,radiation_.severity);
    read(0x1f86,temperature_.severity);
    std::array<std::uint8_t,512> bytes;
    read(0x265e,bytes);
    for (unsigned i=0;i<chargingRate_.size();++i)
        chargingRate_[i]=dos_data::word(bytes, 2 * i);
}

InstrumentStatus PlayerState::hud_status() const {
    const auto value=condition(SuitSystem::hud);
    if (value<=0x2000) return InstrumentStatus::offline;
    if (value<=0x8000) return InstrumentStatus::impaired;
    return InstrumentStatus::healthy;
}
InstrumentStatus PlayerState::radar_status() const {
    constexpr InstrumentStatus bands[]={InstrumentStatus::offline,InstrumentStatus::impaired,
                                        InstrumentStatus::healthy,InstrumentStatus::healthy};
    return bands[condition(SuitSystem::radar)>>14];
}

void PlayerState::expose(const Exposure& exposure,unsigned index,std::uint8_t& flash,GameRandom& random) {
    const auto severity=exposure.severity[index];
    if (!severity) return;
    const bool extreme=(severity&0x80)!=0;
    if (!extreme && random.next()<=exposure.threshold[index]) return;
    increase_flash(flash);
    if (damageSuppressed) return;
    if (extreme) { // F20Fh
        for (auto& system:systems_) subtract(system,0x4000);
        subtract(health,0x4000);
        return;
    }
    // Environmental entries 38h–3Ah of FS:1EF9. F244h uses 16-bit shifts.
    constexpr std::array<unsigned,3> strength{1,3,3};
    const auto loss=std::uint16_t(strength.at(severity-0x38)<<((difficulty_+8)&31));
    apply_suit_damage(loss,false,random);
}

unsigned PlayerState::take_hit(std::int8_t power,GameRandom& random,Inventory& inventory) {
    if (damageSuppressed) return 0;
    increase_flash(combatFlash_);
    const auto loss=std::uint16_t(std::uint32_t(power)<<((difficulty_+9)&31));
    apply_suit_damage(loss,true,random);
    unsigned lost=0;
    for (unsigned slot=0;slot<Inventory::capacity;++slot) {
        if (inventory.slots()[slot]==0x17 && random.next()<=0x19) {
            inventory.clear(slot);
            ++lost;
        }
    }
    return lost;
}

void PlayerState::apply_suit_damage(std::uint16_t loss,bool combat,GameRandom& random) {
    auto& shield=condition(SuitSystem::shield);
    const auto damage = [&](std::uint16_t& value, unsigned amount, Sound warning) {
        const auto before = value;
        subtract(value, amount);
        if (before >= 0x4000 && value < 0x4000 && onSound) onSound(warning);
    };
    damage(shield, loss, Sound::warning('0','9'));
    loss=std::uint16_t(loss*2);
    // F131h tests the remaining shield. Environmental damage enters the retry loop directly.
    if (!combat || random.next()>=((unsigned(shield)>>8)>>(difficulty_&31))) {
        for (int attempt=0;attempt<10;++attempt) {
            const auto slot = (random.next() & 14u) / 2;
            if (slot && systems_[slot]) {
                damage(systems_[slot], loss, Sound::warning('0','8'));
                break;
            }
        }
    }
    if ((unsigned(random.next())<<8)>=condition(SuitSystem::bioSupport))
        damage(health, loss >> 2, Sound::warning('1','0'));
}

bool PlayerState::heal(unsigned gain) {
    if (health == full) return false;
    health = static_cast<std::uint16_t>(health + std::min(gain, full - health));
    return true;
}

bool PlayerState::activate_ecm() {
    auto& battery = condition(SuitSystem::battery);
    const bool powered = battery >= 0xc000;
    battery = static_cast<std::uint16_t>(battery - 0xc000);
    ecmIntervals_ = 0x80;
    return powered;
}

bool PlayerState::request_infrared_toggle() {
    // 2805h and 35F4h test the active selector even after another request in this pass.
    if (!infraredActive_ && (!condition(SuitSystem::battery) || condition(SuitSystem::infrared) <= 0x8000))
        return false;
    infraredRequested_ = !infraredRequested_;
    return true;
}

bool PlayerState::recharge(std::uint16_t gain) {
    if (!gain) return false;
    auto& battery=condition(SuitSystem::battery);
    const unsigned sum=unsigned(battery)+gain;
    if (sum<=full) {
        battery = static_cast<std::uint16_t>(sum);
        return true;
    }
    // 3B31h visits all eight words using the old battery until DX is committed.
    bool changed=battery!=full;
    unsigned remaining=sum-full;
    while (remaining) {
        const unsigned before=remaining;
        for (auto& system:systems_) {
            if (system==full) continue;
            changed=true;
            system = static_cast<std::uint16_t>(std::min<unsigned>(full, system + 4));
            if (!--remaining) break;
        }
        if (remaining==before) break;
    }
    battery=full;
    return changed;
}

void PlayerState::update(std::uint16_t ticks,std::uint8_t light,std::uint8_t terrain,GameRandom& random) {
    displayFlash_={combatFlash_,radiationFlash_,temperatureFlash_};
    exposureTicks_+=ticks;
    if (vortex::consumeSampleInterval(exposureTicks_,environmentInterval)) {
        if (ecmIntervals_) --ecmIntervals_;
        if (infraredActive_) {
            const unsigned cost = 64 + 32 * (15 - (condition(SuitSystem::infrared) >> 12));
            auto& battery = condition(SuitSystem::battery);
            // 1A3Eh disables only on borrow. Recharge later in this pass cannot undo it.
            if (battery < cost) infraredRequested_ = false;
            subtract(battery, cost);
        }
        expose(radiation_,terrain&15,radiationFlash_,random);
        expose(temperature_,terrain>>4,temperatureFlash_,random);
        decay_flash(combatFlash_);
        decay_flash(radiationFlash_);
        decay_flash(temperatureFlash_);
    }
    const auto units=std::uint16_t((std::uint32_t(ticks)*chargingRate_[light])>>5);
    const unsigned efficiency=0x8000+(condition(SuitSystem::bioSupport)>>1);
    recharge((std::uint32_t(units)*efficiency)>>16);
    if (condition(SuitSystem::infrared) <= 0x8000) infraredRequested_ = false;
}
}
