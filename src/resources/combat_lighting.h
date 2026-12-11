#pragma once
#include "resources/normal_palette.h"
#include <vector>

namespace woe {
class GameRandom;

// WOE.EXE 2BD4h and the two A0 remaps in the normal display driver.
class CombatLighting {
public:
    explicit CombatLighting(const std::filesystem::path& directory);
    void advance(std::uint16_t ticks,GameRandom&);
    std::uint8_t selector(std::uint8_t light) const;
    bool illuminates(unsigned light) const { return light<48 && remap_[light]; }
    std::uint8_t neighbour(std::uint8_t light) const { return light<48 ? remap_[48+light] : light; }
    const auto& colors() const { return colors_; }
    bool has_colors() const { return hasColors_; }
private:
    struct Program {
        unsigned mode,phase,period;
        std::uint16_t remaining;
        std::vector<std::uint32_t> frames;
    };
    std::array<Program,24> programs_;
    std::array<std::uint8_t,16> rows_;
    std::array<std::uint8_t,96> remap_;
    std::array<Rgb,12> colors_{};
    bool hasColors_{};
};
}
