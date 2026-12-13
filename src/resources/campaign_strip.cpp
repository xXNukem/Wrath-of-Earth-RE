#include "resources/campaign_strip.h"
#include <vortex/core/graphics/indexed_palette.h>
#include <algorithm>
#include <stdexcept>

namespace woe {
CampaignStrip::CampaignStrip(std::vector<std::uint8_t> bytes,bool scroll,const std::array<Rgb,256>& palette)
    : bytes_(std::move(bytes)),indices_(width*height),end_(bytes_.size()),scroll_(scroll) {
    if (!scroll_) {
        if (end_<4) throw std::runtime_error("Missing movie repeat offset");
        end_-=4; // All campaign calls request a single pass.
    }
    try { colors_=vortex::palette::pack(palette,vortex::ChannelEncoding::upperSixBits); }
    catch (const std::invalid_argument&) {throw std::runtime_error("Invalid campaign VGA palette");}
}
unsigned CampaignStrip::byte() {
    if (cursor_>=end_) throw std::runtime_error("Truncated campaign record");
    return bytes_[cursor_++];
}
unsigned CampaignStrip::word() {
    const auto low=byte();
    return low|(byte()<<8);
}
bool CampaignStrip::next() {
    paletteChanged_=false;
    if (finished_) return false;
    if (scroll_) {
        const auto x=word();
        if (x==0xfefe) {
            finished_=true;
            return false;
        }
        auto out=indices_.begin()+row_*width;
        std::fill_n(out,width,0);
        if (x!=0xffff) {
            const auto count=word();
            if (!count || x+count>width) throw std::runtime_error("Invalid campaign scroll row");
            for (unsigned i=0;i<count;++i) out[x+i]=byte();
        }
        row_=(row_+1)%height;
        return true;
    }
    if (cursor_==end_) return false;
    for (unsigned plane=0;plane<4;++plane) {
        unsigned dest=0;
        for (auto skip=word();skip!=0xffff;skip=word()) {
            dest+=skip;
            const auto length=byte();
            const auto count=length ? length : 256;
            if (dest+count>width*height/4) throw std::runtime_error("Invalid campaign plane span");
            for (unsigned i=0;i<count;++i) indices_[4*(dest+i)+plane]=byte();
            dest+=count;
        }
    }
    if (bytes_.at(cursor_)==0xff) byte();
    else {
        try {
            colors_=vortex::palette::generate(vortex::ChannelEncoding::upperSixBits,
                                              [&](unsigned,unsigned){return byte();});
        } catch (const std::invalid_argument&) {throw std::runtime_error("Invalid campaign VGA palette");}
        paletteChanged_=true;
    }
    return true;
}
}
