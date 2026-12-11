#include "resources/normal_palette.h"
#include "resources/hud_screen.h"

#include <vortex/core/graphics/color.h>
#include <fstream>
#include <stdexcept>

namespace woe {
std::uint32_t dac_pixel(const Rgb& dac) {
    const auto expand=[](unsigned n){ return (n<<2)|(n>>4); };
    return vortex::packOpaqueRgb(expand(dac[0]),expand(dac[1]),expand(dac[2]));
}

NormalPalette NormalPalette::load(RscArchive& archive, const std::filesystem::path& reference_exe) {
    return from_screen(HudScreen::load(archive, "H4.PCX").file_palette, reference_exe);
}

NormalPalette NormalPalette::from_screen(const std::array<Rgb, 256>& colors,
                                        const std::filesystem::path& reference_exe) {
    NormalPalette palette{colors};
    for (auto& color : palette.dac)
        for (auto& component : color) component >>= 2;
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
    auto color = dac[index];
    for (auto& component : color) component = (component * 255 + 31) / 63;
    return color;
}
}
