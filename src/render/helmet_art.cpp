#include "render/hud_instruments.h"
#include "resources/hud_resources.h"

#include <vortex/core/graphics/indexed_blit.h>
#include <vortex/core/graphics/indexed_runs.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
constexpr int columns=HudScreen::width, rows=HudScreen::height;
using Indices=std::vector<std::uint8_t>;

void instrumentInk(const HudResources& hud,Indices& pixels,int width) {
    // The contrast DAC also lights two decorative bulbs. Only these H4
    // symbols own HUD ink. Keep their exact indices, including the red IR
    // visor and suit warnings, so contrast changes still affect them.
    constexpr vortex::IndexedRect symbols[]{
        {1,2,10,10},{1,19,10,10},{2,40,8,11},       // mode and compact
        {308,3,12,33},{308,39,12,12},               // contrast, sun and IR
        {2,183,112,21},{2,204,108,36},              // six icons and scales
        {296,183,24,10}                             // replay glyph
    };
    std::array<std::uint8_t,256> ink{};
    for (unsigned i=1;i<=15;++i) ink[i]=std::uint8_t(i);
    for (const auto& area:symbols) {
        auto destination=area;
        if (area.x>=columns/2) destination.x+=width-columns;
        if (!vortex::blitIndexed(hud.helmet.indices.data(),columns,rows,columns,area,
                                 pixels.data(),width,rows,width,destination,-1,{false,false,ink.data()}))
            throw std::logic_error("Invalid H4 instrument");
    }
}

Indices helmetDrawing(const HudResources& hud) {
    // H4 and piece 30 have no index zero. Reserve it for the open visor,
    // resolving the aperture at source resolution before expanding the art.
    Indices drawing(hud.helmet.indices.begin(),hud.helmet.indices.end());
    constexpr std::array<std::uint8_t,256> clear{};
    if (!vortex::blitIndexed(hud.visor_open.data(),hud.visor_width,hud.visor_height,hud.visor_width,
            {0,0,hud.visor_width,hud.visor_height},drawing.data(),columns,rows,columns,
            {hud.visor_x,hud.visor_y,hud.visor_width,hud.visor_height},0,{false,false,clear.data()}))
        throw std::logic_error("Invalid H4 aperture");
    constexpr vortex::IndexedRect canvas{0,0,columns,rows};
    vortex::IndexedPiece{&hud.bank.pieces[hud.frame_piece],hud.frame_x,hud.frame_y}.blit(canvas,drawing,columns);
    return drawing;
}
}

void HudInstruments::configure(int width,bool frame,const HudResources& hud) {
    if (width<columns || width>23040 || width%2) throw std::invalid_argument("Invalid HUD width");
    if (frame && drawing_.empty()) drawing_=helmetDrawing(hud);
    if (width==width_ && frame==frame_) return;
    width_=width;
    frame_=frame;
    layers_.clear();
    lastMessage_.clear();
    if (classic()) return;
    const vortex::IndexedRect area{0,0,width,rows};
    layers_.set(substrate,area,0,std::array<int,0>{},[&](Indices& pixels) {
        if (!frame) {
            instrumentInk(hud,pixels,width);
        } else if (!vortex::blitIndexed(drawing_.data(),columns,rows,columns,{0,0,columns,rows},
                                        pixels.data(),width,rows,width,area)) {
            throw std::logic_error("Invalid panoramic helmet");
        }
    });
}

void HudInstruments::recolor(const std::array<std::uint32_t,256>& palette,
                             std::vector<std::uint32_t>& background,std::vector<std::uint32_t>& layer) {
    const vortex::IndexedRect area{0,0,width_,rows};
    // Classic DOS draws on H4 and restores piece 30 over the hands.
    // Other layouts use the indexed foreground over a transparent base.
    if (classic() && !vortex::composeIndexed({drawing_.data(),columns,rows,palette.data(),nullptr,0},
                                             columns,area,background.data(),columns,rows,columns,area))
        throw std::logic_error("Invalid classic helmet");
    layers_.invalidate(area);
    repaint(palette,background,layer);
}

// First output texel of an H4 column under blitIndexed's Fixed16 sampling.
int HudInstruments::frameColumn(int x) const {
    if (!frame_) return x<columns/2 ? x : x+width_-columns;
    const int step=(columns<<16)/width_;
    return std::min(width_,((x<<16)+step-1)/step);
}

int HudInstruments::cursorColumn(int x,int y) const {
    if (!inset()) return x;
    // The central interactive panels and their hit tests stay on the DOS
    // grid. Only the peripheral switches travel with the expanded drawing.
    const int centre=x+inset();
    const int edge=frameColumn(x);
    // The pickup area ends at row 177. Replay starts at (296,183).
    if (y>177) {
        const int weight=std::clamp(x-270,0,26)*std::min(y-177,6);
        return centre+(edge-centre)*weight/(26*6);
    }
    if (y>=134) return centre;
    // Selection lists begin at 24, the visor ends at 287. Interpolate
    // through the gaps to the switches at 0..11 and 308..319.
    const int gap=x<24 ? 13 : 21;
    const int side=std::clamp(std::max(24-x,x-287),0,gap);
    const int weight=std::clamp(134-y,0,22);
    return centre+(edge-centre)*side*weight/(gap*22);
}
}
