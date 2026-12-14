#include "resources/defeat_page.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/indexed_palette.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
enum class PlaneStyle { logo, male, female, difficulty };
void draw(std::vector<std::uint8_t>& indices,const std::vector<std::uint8_t>& data,
          std::size_t offset,std::size_t end,unsigned x,unsigned y,PlaneStyle style = PlaneStyle::logo) {
    if (indices.size() != 320 * 240) throw std::invalid_argument("Invalid VGA page");
    if (end>data.size()) throw std::runtime_error("Invalid defeat frame directory");
    const auto next=[&] {
        if (offset>=end) throw std::runtime_error("Truncated defeat frame");
        return data[offset++];
    };
    const auto escape=data.at(0);
    ++offset;
    for (unsigned plane=0;plane<4;++plane) {
        unsigned column=x+plane,row=y;
        for (;;) {
            auto value = next();
            unsigned count = 1;
            if (value==escape) {
                count=next();
                if (count==0xfe) break;
                if (count==0xff) { column+=4; row=y; continue; }
                value=next();
                if (!count) count=256;
            }
            if (column>=320 || count>240-row) throw std::runtime_error("Defeat run outside page");
            // 41F6h advances DI by 100h for every logical row. The line
            // compare restarts the VGA address counter, preserving its pitch.
            const bool suits = style == PlaneStyle::male || style == PlaneStyle::female;
            if (style == PlaneStyle::difficulty || value != (suits ? 0x10 : 0x80)) {
                if (suits && ((column < 160) == (style == PlaneStyle::female))) value += 40;
                for (unsigned i=0;i<count;++i) indices[(row+i)*320+column]=value;
            }
            row+=count;
        }
    }
    if (offset!=end) throw std::runtime_error("Trailing data in defeat frame");
}
}

void draw_suits(std::vector<std::uint8_t>& page, const std::vector<std::uint8_t>& data, bool female) {
    draw(page,data,0,data.size(),20,29,female ? PlaneStyle::female : PlaneStyle::male);
}

void draw_difficulty(std::vector<std::uint8_t>& page, const std::vector<std::uint8_t>& data, unsigned choice) {
    // FS:1C82h gives DI, BX and the three record offsets. Each SI starts at offset+1.
    constexpr std::array<unsigned,3> offsets{0,13656,27352};
    const auto start = offsets.at(choice);
    const auto end = choice+1 < offsets.size() ? offsets[choice+1]+1 : data.size();
    draw(page,data,start,end,144,10,PlaneStyle::difficulty);
}

std::vector<std::uint8_t> title_page(RscArchive& archive) {
    std::vector<std::uint8_t> indices(320*240);
    const auto logo=archive.read("WO",0,0x4000);
    draw(indices,logo,0,logo.size(),14,149);
    return indices;
}

DefeatPage::DefeatPage(RscArchive& archive,const DefeatGraphics& graphics)
    : indices(title_page(archive)),frames_(graphics.frames),animation_(archive.read("DE")) {
    colors=vortex::palette::pack(graphics.palette,vortex::ChannelEncoding::upperSixBits);
    draw(indices,animation_,0,frames_.front(),36,80);
}
void DefeatPage::draw_frame(unsigned frame) {
    const auto start=frames_.at(frame);
    const auto end=frame+1<frames_.size() ? frames_[frame+1] : animation_.size();
    draw(indices,animation_,start,end,108,80);
}
}
