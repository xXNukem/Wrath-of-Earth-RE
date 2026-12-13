#include "render/helmet.h"
#include "app/campaign_presentation.h"
#include "render/first_person_weapon.h"
#include "render/hud_canvas.h"
#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"

#include <vortex/core/graphics/channel_fade.h>
#include <vortex/core/graphics/color.h>
#include <vortex/core/graphics/indexed_blit.h>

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
vortex::OverlayLayout layout(Viewport world) {
    // At 1x DOS displays a 2x2 VGA block per sample. From 2x onward the
    // renderer supplies one world sample per output pixel.
    const int scale=std::max(2,world.scale);
    return {HudScreen::width*scale,HudScreen::height*scale,HudScreen::width,HudScreen::height,
            HudScreen::height,false,{HudResources::visor_x*scale,HudResources::visor_y*scale,
                                     world.width(),world.height(),scale/world.scale}};
}
}

Helmet::Helmet(const std::filesystem::path& directory, Viewport world)
    : directory_(directory),layout_(layout(world)), layer_(HudScreen::width*HudScreen::height) {
    RscArchive archive(directory / "WOE.RSC");
    resources_=std::make_shared<HudResources>(HudResources::load(archive,directory / "WOE.EXE"));
    const auto& hud=*resources_;
    palette_=vortex::palette::pack(hud.palette.dac,vortex::ChannelEncoding::upperSixBits);
    prepare_background();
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
    prepare_background();
    instruments_.recolor(palette_,background_,layer_);
    return true;
}

void Helmet::prepare_background() {
    const auto& hud=*resources_;
    const auto& palette=palette_;
    const auto place=[&](const std::uint8_t* source,int w,int h,int x,int y,
                         const std::uint32_t* colors,int key) {
        if (!vortex::composeIndexed({source,w,h,colors,nullptr,key},w,{0,0,w,h},
                                    layer_.data(),HudScreen::width,HudScreen::height,HudScreen::width,
                                    {x,y,w,h}))
            throw std::logic_error("Invalid indexed helmet layer");
    };
    place(hud.helmet.indices.data(),HudScreen::width,HudScreen::height,0,0,palette.data(),-1);
    // Only the aperture exposes the world. H4 also uses FFh outside the visor.
    const std::array<std::uint32_t,256> clear{};
    place(hud.visor_open.data(),hud.visor_width,hud.visor_height,hud.visor_x,hud.visor_y,clear.data(),0);
    VisorPiece{&hud.bank.pieces[hud.frame_piece],hud.frame_x,hud.frame_y}.compose(
        {0,0,HudScreen::width,HudScreen::height},palette,layer_,HudScreen::width);
    background_=layer_;
}

bool Helmet::update(const Level& level,CameraPose pose,ColumnRay direction,unsigned stride,
                    std::uint64_t ticks,const HudReadouts& inputs) {
    return instruments_.update(*resources_,level,pose,direction,stride,ticks,inputs,palette_,background_,layer_);
}

void Helmet::present(const HudPage& page,CampaignPresentation* campaign) {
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
            canvas.text(*resources_,cmd.glyphs,20,30);
            return {20,30,288,HudCanvas::textRun(*resources_,cmd.glyphs).height(8,5)};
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
