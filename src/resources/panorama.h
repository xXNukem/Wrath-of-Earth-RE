#pragma once

#include <array>
#include <vector>
#include <cstdint>

namespace woe {
class RscArchive;
class Panorama {
public:
    static Panorama load(const std::vector<std::uint8_t>& pcx, RscArchive& archive);
    Panorama with_image(const std::vector<std::uint8_t>& pcx) const;
    // Display coordinates within the 256 x 82 upper half, at resting camera height.
    std::uint8_t sample(unsigned heading, unsigned x, unsigned y) const;

    static constexpr int stride = 640, lead_rows = 3;
    const auto& pixels() const { return pixels_; }
private:
    std::array<std::uint8_t, (lead_rows + 82) * stride> pixels_;
};
}
