#pragma once
#include "resources/normal_palette.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace woe {
class RscArchive;
std::vector<std::uint8_t> title_page(RscArchive&);

// 4298h, 4318h and 4398h use variants of the same four-plane WO encoding.
void draw_suits(std::vector<std::uint8_t>& page, const std::vector<std::uint8_t>& data, bool female);
void draw_difficulty(std::vector<std::uint8_t>& page, const std::vector<std::uint8_t>& data, unsigned choice);

struct DefeatGraphics {
    std::array<std::uint16_t,9> frames;
    std::array<Rgb,256> palette{};
};

// DOS 4058h/41F6h compose WO and the DE animation on the same VGA page.
class DefeatPage {
public:
    DefeatPage(RscArchive&,const DefeatGraphics&);
    void draw_frame(unsigned frame);
    std::vector<std::uint8_t> indices;
    std::array<std::uint32_t,256> colors;
private:
    // Offsets and palette are a snapshot. The source graphics can expire after construction.
    decltype(DefeatGraphics::frames) frames_;
    std::vector<std::uint8_t> animation_;
};
}
