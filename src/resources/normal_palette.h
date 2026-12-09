#pragma once

#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
class RscArchive;
using Rgb = std::array<std::uint8_t, 3>;

struct NormalPalette {
    std::array<Rgb, 256> dac;
    Rgb rgb8(std::uint8_t index) const;
    static NormalPalette from_screen(const std::array<Rgb, 256>& colors,
                                     const std::filesystem::path& reference_exe);
    static NormalPalette load(RscArchive& archive, const std::filesystem::path& reference_exe);
};
}
