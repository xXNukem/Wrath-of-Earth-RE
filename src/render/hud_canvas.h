#pragma once
#include "resources/hud_resources.h"
#include <vortex/core/graphics/pixel_canvas.h>
#include <vortex/core/graphics/indexed_text.h>
#include <stdexcept>

namespace woe {
struct HudCanvas : vortex::IndexedCanvas {
    using IndexedCanvas::IndexedCanvas;
    HudCanvas(const IndexedCanvas& view) : IndexedCanvas(view) {}

    static auto textRun(const HudResources& hud,const std::vector<std::uint8_t>& codes) {
        const std::string_view bytes{codes.empty()?"":reinterpret_cast<const char*>(codes.data()),codes.size()};
        return vortex::GlyphRun{bytes,[&hud](std::string_view input,std::size_t offset) {
            const auto code=std::uint8_t(input[offset]);
            using Glyph=vortex::BitmapGlyph;
            using Kind=vortex::GlyphKind;
            if (code==0xff) return Glyph{{0,1,Kind::end}};
            if (code==0xfe) return Glyph{{0,1,Kind::line}};
            if (code==0xfd) return Glyph{{4,1,Kind::gap}};
            if (code==0xfc) {
                static const auto block=[] {std::array<std::uint8_t,20> b{};b.fill(0xd1);return b;}();
                return Glyph{{5},{block.data(),4,5}};
            }
            const auto& g=hud.glyphs.at(code);
            // DOS stores each column contiguously. Zero is keyed before tint.
            return Glyph{{int(g.width)+1},{g.width?g.columns.data():nullptr,int(g.width),5,5,0,0,false,true}};
        }};
    }
    void text(const HudResources& hud,const std::vector<std::uint8_t>& codes,int x,int y,int color=0x31) {
        if (codes.empty() || pixels.empty()) return;
        static const auto inks=[] {
            std::array<std::array<std::uint8_t,256>,3> result{};
            for (unsigned i=0;i<256;++i) {
                result[0][i]=std::uint8_t(i+0x31);
                result[1][i]=std::uint8_t(i+0x35);
                result[2][i]=std::uint8_t(i+0x3d);
            }
            return result;
        }();
        const auto ink=inks[color==0x3d?2:color==0x35?1:0].data();
        const vortex::TextCanvas<std::uint8_t> target{
            pixels.data(),box.width,box.height,box.width,nullptr,0,ink};
        vortex::TextLayout layout{x-box.x,y-box.y,8,304-box.x};
        layout.wrap=vortex::TextWrap::clipStarts;
        target.draw(textRun(hud,codes),layout);
    }
    void panel(const HudResources::Panel& p) {
        const int x=4*p.byteX+4,y=int(p.centerY)-int(p.halfHeight);
        const int w=p.halfWidthBytes*8,h=p.halfHeight*2;
        border({x-1,y-1,w+2,h+2},1);
        if (p.shaded) fill(x,y,w,h,10,true);
    }
};

}
