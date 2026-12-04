#include "resources/normal_palette.h"
#include "resources/rsc_archive.h"

#include <fstream>
#include <stdexcept>

namespace woe {
namespace {
// RE-007 follows the H4.PCX source cursor across 320 x 240 RLE pixels.
std::size_t palette_start(const std::vector<std::uint8_t>& pcx) {
    if (pcx.size() < 128 || pcx[0] != 10 || pcx[2] != 1 || pcx[3] != 8 || pcx[65] != 1)
        throw std::runtime_error("Invalid indexed H4.PCX header");
    const auto word = [&](unsigned pos) { return pcx[pos] | (pcx[pos + 1] << 8); };
    if (word(8) - word(4) != 319 || word(10) - word(6) != 239 || word(66) != 320)
        throw std::runtime_error("Unexpected H4.PCX dimensions or stride");
    std::size_t cursor = 128;
    unsigned remaining = 320 * 240;
    while (remaining) {
        if (cursor >= pcx.size()) throw std::runtime_error("Truncated H4.PCX pixel stream");
        const auto code = pcx[cursor++];
        unsigned count = 1;
        if (code >= 192) {
            count = code & 63;
            if (!count || cursor == pcx.size()) throw std::runtime_error("Invalid H4.PCX run");
            ++cursor;
        }
        if (count > remaining) throw std::runtime_error("H4.PCX pixel count exceeded");
        remaining -= count;
    }
    if (pcx.size() - cursor != 769 || pcx[cursor] != 12)
        throw std::runtime_error("Invalid H4.PCX palette");
    return cursor + 1;
}
}

NormalPalette NormalPalette::load(RscArchive& archive, const std::filesystem::path& reference_exe) {
    const auto pcx = archive.read("H4.PCX");
    auto cursor = palette_start(pcx);
    NormalPalette palette;
    for (auto& color : palette.dac)
        for (auto& component : color) component = pcx[cursor++] >> 2;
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
