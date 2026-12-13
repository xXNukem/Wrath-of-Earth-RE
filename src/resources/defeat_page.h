#pragma once
#include "resources/normal_palette.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace woe {
class RscArchive;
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
    void draw(const std::vector<std::uint8_t>&,std::size_t offset,std::size_t end,unsigned x,unsigned y);
};
}
