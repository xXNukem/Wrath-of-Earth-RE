#pragma once

#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
class RscArchive;
using Rgb = std::array<std::uint8_t, 3>;

// DOSBox-X scanout replicates the two high bits of each six-bit DAC channel.
std::uint32_t dac_pixel(const Rgb&);

struct NormalPalette {
    std::array<Rgb, 256> dac;
    Rgb rgb8(std::uint8_t index) const;
    static NormalPalette from_screen(const std::array<Rgb, 256>& colors,
                                     const std::filesystem::path& reference_exe);
    static NormalPalette load(RscArchive& archive, const std::filesystem::path& reference_exe);
};
}
