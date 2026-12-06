#include "resources/panorama.h"
#include "resources/level.h"
#include <algorithm>
#include <stdexcept>

namespace woe {
Panorama Panorama::load(const Level& level) {
    const auto pcx = level.panorama_stream();
    if (pcx.size() < 128 || pcx[0] != 10 || pcx[2] != 1 || pcx[3] != 8 ||
        pcx[4] || pcx[5] || pcx[6] || pcx[7] || pcx[8] != 255 || pcx[9] != 1 ||
        pcx[10] != 81 || pcx[11] || pcx[65] != 1 || pcx[66] || pcx[67] != 2)
        throw std::runtime_error("Invalid level panorama header");
    Panorama result;
    // At rest GS:16A5A = -48. The first three rows address the end of the
    // adjacent level descriptor block (GS:16A5E through GS:1865D).
    std::copy_n(level.decoded().begin() + 0x29c00 - lead_rows * stride,
                lead_rows * stride, result.pixels_.begin());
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
        std::copy_n(dst, 128, dst + 512);
    }
    return result;
}

std::uint8_t Panorama::sample(unsigned heading, unsigned x, unsigned y) const {
    const unsigned origin = (4095 - (heading & 4095)) >> 3;
    return pixels_.at(y * stride + origin + x / 2);
}
}
