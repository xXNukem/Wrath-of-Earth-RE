#include "render/helmet.h"
#include "app/campaign_presentation.h"
#include "render/hud_canvas.h"
#include "render/hud_state.h"
#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"
#include "resources/sound.h"
#include "localization/catalog.h"
#include "localization/font.h"
#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/graphics/pixel_canvas.h>

#include <vortex/core/graphics/channel_fade.h>
#include <vortex/core/graphics/color.h>
#include <vortex/core/graphics/frame_operations.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace woe {
namespace {
// 3B78h advances each DAC component on a 25-step integer line.
// When the component is the major axis, DOS stops at the first pixel of the next column.
unsigned fadeComponent(unsigned value,unsigned light,bool fadingOut) {
    return fadingOut ? vortex::channelFade<25,63>(value,0,25-light)
                     : vortex::channelFade<25,63>(0,value,light);
}
}

vortex::OverlayLayout Helmet::layout(const Viewport& world) {
    if (world.tables) {
        const int rows=world.canvasRows*world.scale;
        // Even width keeps the original instrument grid centred. Round out
        // at fractional MAX so the frame reaches both physical edges.
        const int columns=2*int(std::ceil(120.*world.width()/rows));
        return {world.width(),rows,columns,240,240,true,
                {0,0,world.width(),world.height(),1,world.height()-rows}};
    }
    // At 1x DOS displays a 2x2 VGA block per sample. From 2x onward the
    // renderer supplies one world sample per output pixel.
    const int scale=std::max(2,world.scale);
    return {HudScreen::width*scale,HudScreen::height*scale,HudScreen::width,HudScreen::height,
            HudScreen::height,false,{HudResources::visor_x*scale,HudResources::visor_y*scale,
                                     world.width(),world.height(),scale/world.scale}};
}

Helmet::Helmet(const std::filesystem::path& directory, const Viewport& world)
    : directory_(directory) {
    RscArchive archive(directory / "WOE.RSC");
    resources_=std::make_shared<HudResources>(HudResources::load(archive,directory / "WOE.EXE"));
    const auto& hud=*resources_;
    palette_=vortex::palette::pack(hud.palette.dac,vortex::ChannelEncoding::upperSixBits);
    configure(world);
}

void Helmet::language(Language language) {
    if (resources_->language == language) return;
    resources_->language = language;
    instruments_.invalidate_text();
    page_.reset();
}

void Helmet::configure(const Viewport& world) {
    layout_=layout(world);
    instruments_.configure(layout_.logicalWidth,world.helmetFrame,*resources_);
    magnification_=world.magnification();
    layer_.resize(std::size_t(layout_.logicalWidth)*HudScreen::height);
    background_.assign(layer_.size(),0);
    instruments_.recolor(palette_,background_,layer_);
}

const std::vector<std::uint32_t>* Helmet::full_page() {
    if (!campaignPixels_ && !showingPage_) return nullptr;
    const auto& pixels=overlay();
    if (!channels_) return &pixels;
    pagePixels_.resize(pixels.size());
    vortex::applyChannelTables(pixels.data(),pagePixels_.data(),pixels.size(),*channels_);
    return &pagePixels_;
}

bool Helmet::set_contrast(const HudReadouts& state,NormalPalette& worldPalette,std::array<std::uint32_t,256>& worldColors) {
    const auto brightness=state.brightness>>(state.controller()!=InstrumentStatus::healthy);
    const auto& ramp = resources_->contrastRamps.at(state.contrastRamp);
    const bool rampChanged=contrastRamp_!=state.contrastRamp || brightness_!=brightness;
    const auto read=[&](auto i){return worldPalette.dac[i];};
    const bool cycling=vortex::palette::update(palette_,16,12,vortex::ChannelEncoding::upperSixBits,read);
    if (!rampChanged && !cycling && palette_[0]==worldColors[0]) return false;
    palette_[0]=worldColors[0];
    if (rampChanged) {
        contrastRamp_=state.contrastRamp;
        brightness_=brightness;
        // Indexed world materials use normalized RGB. The helmet uses DAC bit replication.
        vortex::palette::update(worldColors,1,15,vortex::ChannelEncoding::nearestSixBits,[&](auto i) {
            const auto component=[&](unsigned c){return std::uint8_t(ramp[3*(i-1)+c]*brightness_/100);};
            return Rgb{component(0),component(1),component(2)};
        },&worldPalette.dac);
        vortex::palette::update(palette_,1,15,vortex::ChannelEncoding::upperSixBits,read);
    }
    instruments_.recolor(palette_,background_,layer_);
    return true;
}

bool Helmet::update(const Level& level,CameraPose pose,ColumnRay direction,unsigned stride,
                    std::uint64_t ticks,const HudReadouts& inputs) {
    return instruments_.update(*resources_,level,pose,direction,stride,ticks,inputs,palette_,background_,layer_,magnification_);
}

void Helmet::present(const HudPage& page,CampaignPresentation* campaign) {
    subtitled_.clear();
    showingPage_=false;
    campaignPixels_=nullptr;
    channels_=nullptr;
    if (campaign && (campaign->active() || campaign->has_image())) {
        channels_=campaign->transform();
        if (campaign->has_image()) campaignPixels_=&campaign->image();
        return;
    }
    showingPage_=page.screen>=0;
    if (!showingPage_) return;
    if (page.screen!=4 && !screens_.count(page.screen)) {
        if (page.screen > std::numeric_limits<unsigned char>::max() - '0') {
            throw std::out_of_range("Invalid HUD screen number");
        }
        RscArchive archive(directory_/"WOE.RSC");
        const std::string name{'H', char('0' + page.screen)};
        screens_.emplace(page.screen,HudScreen::load(archive,name+".PCX"));
    }
    const auto& screen=page.screen==4 ? resources_->helmet : screens_.at(page.screen);
    const auto colors=[&] {
        constexpr auto scanout=vortex::ChannelEncoding::upperSixBits;
        return vortex::palette::generate(scanout,[&](unsigned i,unsigned component) {
            unsigned dac=page.screen==4 ? resources_->palette.dac[i][component]
                                       : vortex::channelLevel(screen.file_palette[i][component],scanout);
            if (page.screen==4 && i>0 && i<16)
                dac=resources_->contrastRamps[contrastRamp_][3*(i-1)+component]*brightness_/100;
            return i ? fadeComponent(dac,page.light,page.fadingOut) : 0u;
        });
    };
    const auto annotate=[&](HudCanvas canvas,const HudCommand& cmd)->vortex::IndexedRect {
        if (cmd.op==HudOpcode::text) {
            const bool localized = resources_->language != Language::english;
            const int left = localized && page.screen==4 ? 42 : 20;
            const int accent = localized ? 2 : 0;
            canvas.text(*resources_,cmd.glyphs,left,30);
            return {left,30-accent,308-left,HudCanvas::textRun(*resources_,cmd.glyphs).height(8,5)+accent};
        }
        const auto& a=cmd.args;
        constexpr unsigned limit = std::numeric_limits<int>::max();
        if (a[0] > limit || a[1] > limit || a[2] > limit || a[3] > limit) {
            throw std::out_of_range("Invalid HUD line coordinate");
        }
        const int x = int(a[0]), y = int(a[1]), xx = int(a[2]), yy = int(a[3]);
        canvas.line(x, y, xx, yy, std::uint8_t(a[4]), vortex::VerticalEndpoint::ExcludeBottom);
        if (x >= HudScreen::width || xx >= HudScreen::width || y >= HudScreen::height ||
            yy >= HudScreen::height) return {};
        return {std::min(x,xx),std::min(y,yy),std::abs(xx-x)+1,std::abs(yy-y)+1};
    };
    const auto portrait=[&](HudCanvas canvas)->vortex::IndexedRect {
        if (!page.portrait) return {};
        canvas.portrait(*resources_, *page.portrait, page.eyes, page.mouth);
        return HudCanvas::portraitBounds;
    };
    // Sample contrast on each new page or fade column. Script annotations
    // precede the portrait in the existing VGA index buffer.
    page_.update({screen.indices.data(),screen.indices.size(),320,240},page.generation,
        {page.light,page.fadingOut},{page.portrait ? int(*page.portrait) : -1,page.eyes,page.mouth},
        page.drawing,colors,annotate,portrait);
}

void Helmet::subtitle(std::uint16_t voice,const LevelData& level,const HudPage& page,const HudReadouts& hud) {
    subtitled_.clear();
    if (!voice || campaignPixels_) return;
    // The original page or radio line already captions the same recording.
    // After a skip the SPC can continue. Retain the caption until it ends.
    const auto matches = [voice](const localization::Text& text) {
        const auto* e = localization::entry(text);
        return e && e->voice.size()==2 && sound_key(e->voice[0],e->voice[1])==voice;
    };
    if (showingPage_) {
        for (const auto& cmd:page.drawing) if (cmd.op==HudOpcode::text && matches(cmd.glyphs)) return;
    } else if (matches(hud.message)) return;
    const auto& codes = captions_.get(resources_->language,voice,level);
    if (codes.empty()) return;
    const auto run = localization::hud_run(*resources_,codes);
    const int width = showingPage_ ? 320 : layout_.logicalWidth;
    // F3–F6 occupy the lower edge of the visor. Below those panels
    // columns [108,248) remain free between the gauges and portrait.
    const bool panel = !showingPage_ && (hud.mode==HudMode::weapons || hud.mode==HudMode::inventory ||
                                         hud.mode==HudMode::systems || hud.mode==HudMode::automap);
    const int span = std::min(run.width(),panel ? 136 : 248);
    const int left = (width-span)/2 + (panel ? 18 : 0);
    vortex::TextLayout box{left,0,panel ? 7 : 8,left+span,240,vortex::TextWrap::words,5};
    const auto extent = run.layout(box,[](const auto&,int,int){});
    if (!extent.fits) return;
    box.top = panel ? 172 : 160-extent.y;
    const auto& base = overlay();
    subtitled_.assign(base.begin(),base.end());
    vortex::PixelCanvas<std::uint32_t> canvas({0,0,width,240},subtitled_);
    const int pad = panel ? 2 : 4;
    canvas.fill(left-pad,box.top-3,span+2*pad,extent.y+11,0x06161aff);
    static const auto ink=[] {
        std::array<std::uint32_t,256> colors{};
        colors.fill(0xe4ffffff);
        colors[210]=0x8ddfddff;
        return colors;
    }();
    const vortex::TextCanvas<std::uint32_t> target{subtitled_.data(),width,240,width,ink.data()};
    target.draw(run,box);
}

const std::vector<std::uint32_t>& Helmet::compose(const std::vector<std::uint32_t>& world) {
    const auto* frame=compositor_.compose(layout_,world,&overlay(),vortex::OverlayKey::zero,nullptr,channels_);
    if (!frame) throw std::logic_error("Invalid CPU helmet composition");
    return *frame;
}

#ifdef WOE_GPU
bool Helmet::compose(vortex::gpu::OverlayPass& pass,SDL_GPUTexture* world,SDL_GPUTexture* target) const {
    vortex::gpu::OverlayLayers layers;
    layers.pixels=&overlay();
    layers.channels=channels_;
    return pass.drawLayers(world,target,layout_,layers);
}
#endif
}
