#pragma once
#include "resources/normal_palette.h"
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
    void advance();
    bool complete() const { return frame_==graphics_.frames.size(); }
    std::vector<std::uint8_t> indices;
    std::array<std::uint32_t,256> colors;
private:
    const DefeatGraphics& graphics_;
    std::vector<std::uint8_t> animation_;
    unsigned frame_{};
    void draw(const std::vector<std::uint8_t>&,std::size_t offset,std::size_t end,unsigned x,unsigned y);
};
}
