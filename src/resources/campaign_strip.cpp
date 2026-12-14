#include "resources/campaign_strip.h"
#include <vortex/core/graphics/indexed_palette.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace woe {
CampaignStrip::CampaignStrip(std::vector<std::uint8_t> bytes,bool scroll,const std::array<Rgb,256>& palette,
                             localization::ScrollRows labels)
    : bytes_(std::move(bytes)),indices_(width*height),end_(bytes_.size()),scroll_(scroll),labels_(std::move(labels)) {
    if (!scroll_) {
        if (end_<4) throw std::runtime_error("Missing movie repeat offset");
        end_-=4; // All campaign calls request a single pass.
    }
    try { colors_=vortex::palette::pack(palette,vortex::ChannelEncoding::upperSixBits); }
    catch (const std::invalid_argument&) {throw std::runtime_error("Invalid campaign VGA palette");}
}
std::uint8_t CampaignStrip::byte() {
    if (cursor_>=end_) throw std::runtime_error("Truncated campaign record");
    return bytes_[cursor_++];
}
unsigned CampaignStrip::word() {
    const unsigned low = byte();
    return low | (unsigned{byte()} << 8);
}
bool CampaignStrip::next() {
    paletteChanged_=false;
    if (finished_) return false;
    if (scroll_) return next_row();
    if (cursor_ == end_) return false;
    read_movie_frame();
    return true;
}

bool CampaignStrip::next_row() {
    const auto x = word();
    if (x == 0xfefe) {
        finished_ = true;
        return false;
    }

    auto out = indices_.begin() + row_ * width;
    std::fill_n(out, width, 0);
    if (x != 0xffff) {
        const auto count = word();
        if (!count || x + count > width) throw std::runtime_error("Invalid campaign scroll row");
        for (unsigned i = 0; i < count; ++i) out[x + i] = byte();
    }
    if (const auto label = labels_.find(line_++); label != labels_.end()) {
        if (label->second.size() != width) throw std::runtime_error("Invalid translated row");
        std::copy_n(label->second.begin(),width,out);
    }
    row_ = (row_ + 1) % height;
    return true;
}

void CampaignStrip::read_movie_frame() {
    for (unsigned plane=0;plane<4;++plane) {
        unsigned dest=0;
        for (auto skip=word();skip!=0xffff;skip=word()) {
            dest+=skip;
            const auto length=byte();
            const unsigned count = length ? length : 256u;
            if (dest+count>width*height/4) throw std::runtime_error("Invalid campaign plane span");
            for (unsigned i=0;i<count;++i) indices_[4*(dest+i)+plane]=byte();
            dest+=count;
        }
    }
    // The marker is either FFh or the first component of a new palette.
    // The trailing repeat offset never supplies a component.
    if (cursor_ == end_) throw std::runtime_error("Truncated campaign record");
    if (bytes_[cursor_] == 0xff) {
        ++cursor_;
        return;
    }
    try {
        colors_ = vortex::palette::generate(vortex::ChannelEncoding::upperSixBits,
                                             [&](unsigned, unsigned) { return byte(); });
    } catch (const std::invalid_argument&) {
        throw std::runtime_error("Invalid campaign VGA palette");
    }
    paletteChanged_ = true;
}
}
