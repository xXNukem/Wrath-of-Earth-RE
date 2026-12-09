#pragma once
#include "resources/hud_resources.h"
#include <vortex/core/graphics/indexed_blit.h>
#include <vortex/core/graphics/integer_line.h>
#include <stdexcept>

namespace woe {
struct HudCanvas {
    vortex::IndexedRect box;
    std::vector<std::uint8_t>& pixels;
    void dot(int x,int y,int color) {
        if (unsigned(x-box.x)<unsigned(box.width) && unsigned(y-box.y)<unsigned(box.height))
            pixels[(y-box.y)*box.width+x-box.x]=static_cast<std::uint8_t>(color);
    }
    void image(const std::uint8_t* src,int w,int h,int x,int y,int key) {
        if (!vortex::blitIndexed(src,w,h,w,{0,0,w,h},pixels.data(),box.width,box.height,box.width,
                                 {x-box.x,y-box.y,w,h},key))
            throw std::logic_error("Invalid HUD blit");
    }
    void line(int x,int y,int endX,int endY,int color,
              vortex::VerticalEndpoint end=vortex::VerticalEndpoint::Include) {
        vortex::visitIntegerLine(x,y,endX,endY,end,[&](int a,int b){dot(a,b,color);});
    }
    void piece(const HudPiece& p,int x,int y) {
        for (const auto& r:p.runs)
            image(p.indices.data()+r.first_index,1,int(r.length),x+int(r.x),y+int(r.y),-1);
    }
    void text(const HudResources& hud,const std::vector<std::uint8_t>& codes,int x,int y,int color=0x31) {
        const int start=x;
        for (auto c:codes) {
            if (c==0xff) break;
            if (c==0xfe) { x=start; y+=8; continue; }
            if (x>=304) continue;
            if (c==0xfd) { x+=4; continue; }
            if (c==0xfc) {
                for (int i=0;i<4;++i) line(x+i,y,x+i,y+4,(color+0xd1)&255);
                x+=5;
                continue;
            }
            const auto& g=hud.glyphs.at(c);
            // DOS stores each column contiguously, with keying before ink translation.
            static const auto inks=[] {
                std::array<std::array<std::uint8_t,256>,3> result{};
                for (unsigned i=0;i<256;++i) {
                    result[0][i]=std::uint8_t(i+0x31);
                    result[1][i]=std::uint8_t(i+0x35);
                    result[2][i]=std::uint8_t(i+0x3d);
                }
                return result;
            }();
            for (unsigned i=0;i<g.width;++i)
                vortex::blitIndexed(g.columns.data()+5*i,1,5,1,{0,0,1,5},pixels.data(),
                                    box.width,box.height,box.width,{x+int(i)-box.x,y-box.y,1,5},
                                    0,{false,false,inks[color==0x3d?2:color==0x35?1:0].data()});
            x+=g.width+1;
        }
    }
    void panel(const HudResources::Panel& p) {
        const int x=4*p.byteX+4,y=int(p.centerY)-int(p.halfHeight);
        const int w=p.halfWidthBytes*8,h=p.halfHeight*2;
        line(x-1,y-1,x-1,y+h,1);
        line(x+w,y-1,x+w,y+h,1);
        line(x,y-1,x+w-1,y-1,1);
        line(x,y+h,x+w-1,y+h,1);
        if (p.shaded)
            for (int j=0;j<h;++j)
                for (int i=j%2;i<w;i+=2) dot(x+i,y+j,10);
    }
};

}
