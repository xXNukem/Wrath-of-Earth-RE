#include "resources/panorama.h"

#include "resources/rsc_archive.h"

#include <vortex/core/graphics/indexed_blit.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
Panorama Panorama::load(const std::vector<std::uint8_t>& pcx, RscArchive& archive) {
    Panorama result;
    // A negative row leaves EAX's high word FFFFh when the driver loads
    // the horizontal origin into AX. The effective address is 64 KiB lower.
    // N_SETUP F1CE copies the block at 0555h to GS:539Ch.
    constexpr auto prefix_size = lead_rows * stride;
    constexpr auto source = 0x0555 + (0x1865e - 0x10000 - prefix_size - 0x539c);
    const auto prefix = archive.read("N_SETUP.DRV", source, prefix_size);
    if (prefix.size() != prefix_size) throw std::runtime_error("Incomplete panorama prefix");
    std::copy(prefix.begin(), prefix.end(), result.pixels_.begin());
    return result.with_image(pcx);
}

Panorama Panorama::with_image(const std::vector<std::uint8_t>& pcx) const {
    if (pcx.size() < 128 || pcx[0] != 10 || pcx[2] != 1 || pcx[3] != 8 ||
        pcx[4] || pcx[5] || pcx[6] || pcx[7] || pcx[8] != 255 || pcx[9] != 1 ||
        pcx[10] != 81 || pcx[11] || pcx[65] != 1 || pcx[66] || pcx[67] != 2)
        throw std::runtime_error("Invalid level panorama header");
    Panorama result;
    std::copy_n(pixels_.begin(),lead_rows*stride,result.pixels_.begin());
    std::size_t pos = 128;
    for (int row = 0; row < 82; ++row) {
        auto dst = result.pixels_.begin() + (row + lead_rows) * stride;
        for (int x = 0; x < 512;) {
            auto index = pcx.at(pos++);
            int count = 1;
            if (index > 0xc0) {
                count = index & 63;
                index = pcx.at(pos++);
            }
            if (count > 512 - x) throw std::runtime_error("Panorama run crosses row");
            std::fill_n(dst + x, count, index);
            x += count;
        }
        // The wrapped tail and prefix are disjoint indexed row regions.
        auto* pixels=result.pixels_.data()+(row+lead_rows)*stride;
        vortex::blitIndexed(pixels,128,1,stride,{0,0,128,1},
                            pixels+512,128,1,stride,{0,0,128,1});
    }
    // Reserve the unused column in the prepared texture for I_NORM:451Ah.
    // Both skies stay resident across view switches.
    constexpr int height = lead_rows + 82;
    if (!vortex::fillIndexed(result.pixels_.data(), stride, height, stride,
                             {infrared_column, 0, 1, height}, 0xc0))
        throw std::runtime_error("Invalid infrared sky column");
    return result;
}

std::uint8_t Panorama::sample(unsigned heading, unsigned x, unsigned y) const {
    if (x >= 256 || y >= 82) throw std::out_of_range("Panorama sample outside the viewport");
    const unsigned origin = (4095 - (heading & 4095)) >> 3;
    return pixels_.at(y * stride + origin + x / 2);
}
}
