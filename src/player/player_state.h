#pragma once
#include "player/instrument_status.h"
#include "resources/sound.h"

#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
class GameRandom;
class Inventory;
enum class SuitSystem : unsigned { shield, communications, hud, bioSupport, weapons, radar, infrared, battery };

class PlayerState {
public:
    explicit PlayerState(const std::filesystem::path& executable, std::uint8_t difficulty=1);
    void update(std::uint16_t ticks, std::uint8_t light, std::uint8_t terrain, GameRandom& random);

    SoundSink onSound;
    unsigned take_hit(std::int8_t power,GameRandom&,Inventory&); // Number of ECM destruction messages.
    bool dead() const { return health==0; }
    const auto& display_flash() const { return displayFlash_; }
    std::uint8_t combat_flash() const { return combatFlash_; }

    std::uint16_t health=0xffff;
    bool damageSuppressed{}; // GS:14639h gates losses after the exposure flash.
    std::uint16_t& condition(SuitSystem system) { return systems_.at(static_cast<unsigned>(system)); }
    std::uint16_t condition(SuitSystem system) const { return systems_.at(static_cast<unsigned>(system)); }
    bool recharge(std::uint16_t gain);
    bool heal(unsigned gain);
    void restore_suit() { systems_.fill(0xffff); }
    unsigned difficulty() const { return difficulty_; }
    bool activate_ecm();
    unsigned ecm_intervals() const { return ecmIntervals_; }
    // 14EFh commits the request once per play pass, before input and power accounting.
    void begin_view() { infraredActive_ = infraredRequested_; }
    bool infrared_active() const { return infraredActive_; }
    bool request_infrared_toggle();
    InstrumentStatus hud_status() const;
    InstrumentStatus radar_status() const;
    bool environment_due(std::uint16_t ticks) const { return std::uint16_t(exposureTicks_+ticks)>=environmentInterval; }
    std::uint16_t exposure_ticks() const { return exposureTicks_; }
    std::uint8_t radiation_flash() const { return radiationFlash_; }
    std::uint8_t temperature_flash() const { return temperatureFlash_; }
private:
    struct Exposure {
        std::array<std::uint8_t,16> threshold, severity;
    };
    Exposure radiation_, temperature_;
    std::array<std::uint16_t,256> chargingRate_;
    std::array<std::uint16_t,8> systems_;
    static constexpr unsigned environmentInterval=64;
    std::uint16_t exposureTicks_{};
    std::array<std::uint8_t,3> displayFlash_{}; // DAC[0] written before the 64-tick evaluation.
    std::uint8_t difficulty_, radiationFlash_{}, temperatureFlash_{}, combatFlash_{};
    void apply_suit_damage(std::uint16_t loss,bool combat,GameRandom&);
    void expose(const Exposure&, unsigned index, std::uint8_t& flash, GameRandom&);
    std::uint8_t ecmIntervals_{};
    bool infraredActive_{}, infraredRequested_{};
};
}
