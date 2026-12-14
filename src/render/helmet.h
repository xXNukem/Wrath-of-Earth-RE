#pragma once

#include "geometry/viewport.h"
#include "localization/captions.h"
#include "render/hud_instruments.h"
#include "render/hud_page.h"

#include <vortex/core/graphics/indexed_page.h>
#include <vortex/core/graphics/overlay_frame.h>
#ifdef WOE_GPU
#include <vortex/gpu/overlay_pass.h>
#endif

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace woe {
// Resident DOS resources and shared presentation cache across level loads.
class CampaignPresentation;
class Helmet {
public:
    Helmet(const std::filesystem::path& directory, const Viewport& world);
    static vortex::OverlayLayout layout(const Viewport&);
    void language(Language);
    void subtitle(std::uint16_t voice,const LevelData&,const HudPage&,const HudReadouts&);
    void configure(const Viewport&);
    // Full-screen pages keep their own 4:3 presentation, including fades.
    const std::vector<std::uint32_t>* full_page();
    void reset() { subtitled_.clear(); instruments_.reset(); page_.reset(); showingPage_=false; campaignPixels_=nullptr; channels_=nullptr; }
    const HudResources& resources() const { return *resources_; }
    std::shared_ptr<const HudBank> shared_bank() const { return {resources_, &resources_->bank}; }
    // When present, the campaign owns the pixels and channels until composition.
    void present(const HudPage& page, CampaignPresentation* campaign = nullptr);
    bool set_contrast(const HudReadouts&,NormalPalette& worldPalette,std::array<std::uint32_t,256>& worldColors);
    bool update(const Level& level,CameraPose pose,ColumnRay direction,unsigned stride,
                std::uint64_t ticks,const HudReadouts& inputs);
    int width() const { return layout_.width; }
    int height() const { return layout_.height; }
    const std::vector<std::uint32_t>& compose(const std::vector<std::uint32_t>& world);
#ifdef WOE_GPU
    bool compose(vortex::gpu::OverlayPass&, SDL_GPUTexture* world, SDL_GPUTexture* target) const;
#endif
private:
    std::filesystem::path directory_;
    unsigned contrastRamp_=1, brightness_=100;
    std::map<int,HudScreen> screens_;
    vortex::IndexedPage<std::pair<unsigned,bool>,std::array<int,3>> page_;
    bool showingPage_{};
    const std::vector<std::uint32_t>* campaignPixels_{};
    const vortex::ChannelTables* channels_{};
    localization::Captions captions_;
    std::vector<std::uint32_t> subtitled_;
    const auto& overlay() const {
        if (!subtitled_.empty()) return subtitled_;
        if (campaignPixels_) return *campaignPixels_;
        return showingPage_ ? page_.pixels() : layer_;
    }
    double magnification_=1;
    std::vector<std::uint32_t> pagePixels_;
    vortex::OverlayLayout layout_;
    vortex::OverlayComposer compositor_;
    std::shared_ptr<HudResources> resources_;
    std::array<std::uint32_t,256> palette_{};
    HudInstruments instruments_;
    std::vector<std::uint32_t> layer_, background_;
};
}
