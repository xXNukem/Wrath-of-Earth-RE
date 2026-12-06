#pragma once

#include <array>
#include <cstdint>

namespace woe {
class Level;
class RscArchive;
class Panorama {
public:
    static Panorama load(const Level& level, RscArchive& archive);
    // Display coordinates within the 256 x 82 upper half, at resting camera height.
    std::uint8_t sample(unsigned heading, unsigned x, unsigned y) const;

private:
    static constexpr int stride = 640, lead_rows = 3;
    std::array<std::uint8_t, (lead_rows + 82) * stride> pixels_;
};
}
