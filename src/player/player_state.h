#pragma once
#include "player/instrument_status.h"
#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
class GameRandom;
enum class SuitSystem : unsigned { shield, communications, hud, bioSupport, weapons, radar, infrared, battery };

class PlayerState {
public:
    explicit PlayerState(const std::filesystem::path& executable, std::uint8_t difficulty=1);
    void update(std::uint16_t ticks, std::uint8_t light, std::uint8_t terrain, GameRandom& random);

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
    InstrumentStatus hud_status() const;
    InstrumentStatus radar_status() const;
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
    std::uint16_t exposureTicks_{};
    std::uint8_t difficulty_, radiationFlash_{}, temperatureFlash_{};
    void expose(const Exposure&, unsigned index, std::uint8_t& flash, GameRandom&);
    std::uint8_t ecmIntervals_{};
};
}
