#include "resources/defeat_page.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/indexed_palette.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
DefeatPage::DefeatPage(RscArchive& archive,const DefeatGraphics& graphics)
    : indices(320*240),frames_(graphics.frames),animation_(archive.read("DE")) {
    colors=vortex::palette::pack(graphics.palette,vortex::ChannelEncoding::upperSixBits);
    const auto logo=archive.read("WO");
    draw(logo,0,logo.size(),14,149);
    draw(animation_,0,frames_.front(),36,80);
}
void DefeatPage::draw_frame(unsigned frame) {
    const auto start=frames_.at(frame);
    const auto end=frame+1<frames_.size() ? frames_[frame+1] : animation_.size();
    draw(animation_,start,end,108,80);
}
void DefeatPage::draw(const std::vector<std::uint8_t>& data,std::size_t offset,std::size_t end,unsigned x,unsigned y) {
    if (end>data.size()) throw std::runtime_error("Invalid defeat frame directory");
    const auto next=[&] {
        if (offset>=end) throw std::runtime_error("Truncated defeat frame");
        return data[offset++];
    };
    const auto escape=next();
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
            if (value!=0x80)
                for (unsigned i=0;i<count;++i) indices[(row+i)*320+column]=value;
            row+=count;
        }
    }
    if (offset!=end) throw std::runtime_error("Trailing data in defeat frame");
}
}
