#include "render/helmet.h"
#include "app/campaign_presentation.h"
#include "render/dac_fade.h"
#include "render/hud_canvas.h"
#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/color.h>
#include <vortex/core/graphics/indexed_blit.h>

namespace woe {
namespace {
// 3B78h advances each DAC component on a 25-step integer line.
// When the component is the major axis, DOS stops at the first pixel of the next column.
unsigned fadeComponent(unsigned value,unsigned light,bool fadingOut) {
    return fadingOut ? value-dac_step<25>(value,25-light) : dac_step<25>(value,light);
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
    : directory_(directory),layout_(layout(world)), layer_(HudScreen::width*HudScreen::height), margins_(HudScreen::height,0) {
    RscArchive archive(directory / "WOE.RSC");
    resources_=std::make_shared<HudResources>(HudResources::load(archive,directory / "WOE.EXE"));
    const auto& hud=*resources_;
    auto& palette=palette_;
    // DOSBox-X expands the six-bit VGA DAC by replicating its high two bits.
    const auto rgb8=[](unsigned dac) { return (dac<<2)|(dac>>4); };
    for (unsigned i=0;i<palette.size();++i) {
        const auto& c=hud.palette.dac[i];
        palette[i]=vortex::packOpaqueRgb(rgb8(c[0]),rgb8(c[1]),rgb8(c[2]));
    }
    prepare_background();
}

bool Helmet::set_contrast(const HudReadouts& state,NormalPalette& worldPalette,std::array<std::uint32_t,256>& worldColors) {
    const auto brightness=state.brightness>>(state.controller()!=InstrumentStatus::healthy);
    if (contrastRamp_==state.contrastRamp && brightness_==brightness) return false;
    contrastRamp_=state.contrastRamp;
    brightness_=brightness;
    const auto& ramp=resources_->contrastRamps.at(contrastRamp_);
    for (unsigned i=1;i<=15;++i) {
        auto& dac=worldPalette.dac[i];
        for (unsigned c=0;c<3;++c) dac[c]=ramp[3*(i-1)+c]*brightness_/100;
        const auto expand=[](unsigned n){return (n<<2)|(n>>4);};
        palette_[i]=vortex::packOpaqueRgb(expand(dac[0]),expand(dac[1]),expand(dac[2]));
        const auto rgb=worldPalette.rgb8(i);
        worldColors[i]=vortex::packOpaqueRgb(rgb[0],rgb[1],rgb[2]);
    }
    prepare_background();
    instruments_.palette_changed();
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
    const auto& frame=hud.bank.pieces[hud.frame_piece];
    for (const auto& run : frame.runs)
        place(frame.indices.data()+run.first_index,1,int(run.length),
              hud.frame_x+int(run.x),hud.frame_y+int(run.y),palette.data(),-1);
    background_=layer_;
}

void Helmet::update(const Level& level,CameraPose pose,ColumnRay direction,unsigned stride,
                    std::uint64_t ticks,const HudReadouts& inputs) {
    instruments_.update(*resources_,level,pose,direction,stride,ticks,inputs,palette_,background_,layer_);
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
    const bool redraw=pageGeneration_!=page.generation;
    const bool recolor=redraw || light_!=page.light || fadingOut_!=page.fadingOut;
    const bool annotate=drawingCount_!=page.drawing.size();
    const std::array<int,3> face{page.portrait?int(*page.portrait):-1,page.eyes,page.mouth};
    if (!recolor && !annotate && face==face_) return;
    if (page.screen!=4 && !screens_.count(page.screen)) {
        RscArchive archive(directory_/"WOE.RSC");
        const std::string name{'H',char('0'+page.screen)};
        screens_.emplace(page.screen,HudScreen::load(archive,name+".PCX"));
    }
    const auto& screen=page.screen==4 ? resources_->helmet : screens_.at(page.screen);
    if (redraw) {
        pageGeneration_=page.generation;
        drawingCount_=0;
        pageIndices_.assign(screen.indices.begin(),screen.indices.end());
        pagePixels_.resize(screen.indices.size());
    }
    if (recolor) {
        light_=page.light;
        fadingOut_=page.fadingOut;
        for (unsigned i=0;i<256;++i) {
            const auto rgb=[&](unsigned component) {
                unsigned dac=page.screen==4?resources_->palette.dac[i][component]:screen.file_palette[i][component]>>2;
                if (page.screen==4 && i>0 && i<16)
                    dac=resources_->contrastRamps[contrastRamp_][3*(i-1)+component]*brightness_/100;
                dac=i?fadeComponent(dac,light_,fadingOut_):0;
                return (dac<<2)|(dac>>4);
            };
            pagePalette_[i]=vortex::packOpaqueRgb(rgb(0),rgb(1),rgb(2));
        }
    }
    const vortex::IndexedRect full{0,0,320,240};
    HudCanvas canvas{full,pageIndices_};
    const auto publish=[&](vortex::IndexedRect r) {
        if (!vortex::composeIndexed({pageIndices_.data(),320,240,pagePalette_.data(),nullptr,-1},320,r,
                                    pagePixels_.data(),320,240,320,r))
            throw std::logic_error("Invalid briefing composition");
    };
    for (;drawingCount_<page.drawing.size();++drawingCount_) {
        const auto& cmd=page.drawing[drawingCount_];
        if (cmd.op==HudOpcode::text) {
            canvas.text(*resources_,cmd.glyphs,20,30);
            if (!recolor) publish({20,30,288,std::min(210,5+8*int(std::count(cmd.glyphs.begin(),cmd.glyphs.end(),254)))});
        } else {
            const auto& a=cmd.args;
            const int x=a[0],y=a[1],xx=a[2],yy=a[3];
            canvas.line(x,y,xx,yy,a[4],vortex::VerticalEndpoint::ExcludeBottom);
            if (!recolor && x<320 && xx<320 && y<240 && yy<240)
                publish({std::min(x,xx),std::min(y,yy),std::abs(xx-x)+1,std::abs(yy-y)+1});
        }
    }
    if (page.portrait && (redraw || face!=face_)) {
        const auto& frames=resources_->portraits.at(*page.portrait);
        canvas.image(frames.at(page.eyes).data(),48,27,248,184,-1);
        canvas.image(frames.at(page.mouth).data()+48*27,48,21,248,211,-1);
        if (!recolor) publish({248,184,48,48});
    }
    face_=face;
    if (recolor) publish(full);
}

const std::vector<std::uint32_t>& Helmet::compose(const std::vector<std::uint32_t>& world) {
    output_.resize(std::size_t(width())*height());
    if (!vortex::composeOverlay(layout_,world,overlay(),output_,[](int){return 0;},
                                [](int,bool){return 0u;},&coordinates_))
        throw std::logic_error("Invalid CPU helmet composition");
    if (channels_) vortex::applyChannelTables(output_.data(),output_.data(),output_.size(),*channels_);
    return output_;
}

#ifdef WOE_GPU
bool Helmet::compose(vortex::gpu::OverlayPass& pass,SDL_GPUTexture* world,SDL_GPUTexture* target) const {
    vortex::gpu::OverlayLayers layers;
    layers.pixels=&overlay();
    layers.channels=channels_;
    return pass.draw(world,target,layout_,margins_,layers);
}
#endif
}
