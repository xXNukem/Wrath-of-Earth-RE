#include "resources/normal_palette.h"
#include "resources/hud_screen.h"

#include <vortex/core/graphics/indexed_palette.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace woe {
std::uint32_t dac_pixel(const Rgb& dac) {
    return vortex::palette::pack(dac,vortex::ChannelEncoding::upperSixBits);
}

NormalPalette NormalPalette::load(RscArchive& archive, const std::filesystem::path& reference_exe) {
    return from_screen(HudScreen::load(archive, "H4.PCX").file_palette, reference_exe);
}

NormalPalette NormalPalette::from_screen(const std::array<Rgb, 256>& colors,
                                        const std::filesystem::path& reference_exe) {
    NormalPalette palette{vortex::palette::quantize(colors,vortex::ChannelEncoding::upperSixBits)};
    palette.dac[0] = {};

    // Default selector 2, brightness 100%. The original ramp stays in WOE.EXE.
    std::array<std::uint8_t, 45> ramp;
    std::ifstream exe(reference_exe, std::ios::binary);
    exe.seekg(0x117c3);
    if (!exe.read(reinterpret_cast<char*>(ramp.data()), ramp.size()))
        throw std::runtime_error("Cannot read normal palette ramp from WOE.EXE");
    for (unsigned i = 0; i < ramp.size(); ++i) {
        if (ramp[i] > 63) throw std::runtime_error("Invalid VGA ramp component");
        palette.dac[1 + i / 3][i % 3] = ramp[i];
    }
    return palette;
}

Rgb NormalPalette::rgb8(std::uint8_t index) const {
    return vortex::palette::expand(dac[index],vortex::ChannelEncoding::nearestSixBits);
}
}
