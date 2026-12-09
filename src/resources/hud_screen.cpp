#include "resources/hud_screen.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <stdexcept>

namespace woe {
HudScreen HudScreen::load(RscArchive& archive, std::string_view name) {
    constexpr auto max_size = 128 + 2 * width * height + 769;
    const auto pcx = archive.read(name, 0, max_size + 1);
    if (pcx.size() < 128 || pcx[0] != 10 || pcx[2] != 1 || pcx[3] != 8 || pcx[65] != 1)
        throw std::runtime_error("Invalid indexed HUD PCX header");
    const auto word = [&](unsigned pos) { return pcx[pos] | (pcx[pos + 1] << 8); };
    if (word(8) - word(4) != 319 || word(10) - word(6) != 239 || word(66) != 320)
        throw std::runtime_error("Unexpected HUD PCX dimensions or stride");
    std::size_t cursor = 128;
    HudScreen screen;
    auto pixel = screen.indices.begin();
    std::size_t remaining = screen.indices.size();
    while (remaining) {
        if (cursor >= pcx.size()) throw std::runtime_error("Truncated HUD PCX pixel stream");
        const auto code = pcx[cursor++];
        unsigned count = 1;
        auto index = code;
        if (code >= 192) {
            count = code & 63;
            if (!count || cursor == pcx.size()) throw std::runtime_error("Invalid HUD PCX run");
            index = pcx[cursor++];
        }
        if (count > remaining) throw std::runtime_error("HUD PCX pixel count exceeded");
        pixel = std::fill_n(pixel, count, index);
        remaining -= count;
    }
    if (pcx.size() - cursor != 769 || pcx[cursor] != 12)
        throw std::runtime_error("Invalid HUD PCX palette");
    ++cursor;
    for (auto& color : screen.file_palette)
        for (auto& component : color) component = pcx[cursor++];
    return screen;
}
}
