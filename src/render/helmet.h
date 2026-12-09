#pragma once

#include <filesystem>
#include <memory>
#include "render/hud_instruments.h"
#include "render/hud_page.h"
#include <map>
#include <vortex/core/graphics/overlay_layout.h>
#include "geometry/viewport.h"
#ifdef WOE_GPU
#include <vortex/gpu/overlay_pass.h>
#endif

namespace woe {
// Resident DOS resources and shared presentation cache across level loads.
class CampaignPresentation;
class Helmet {
public:
    Helmet(const std::filesystem::path& directory, Viewport world);
    void reset() { instruments_.reset(); pageGeneration_.reset(); showingPage_=false; campaignPixels_=nullptr; channels_=nullptr; }
    const HudResources& resources() const { return *resources_; }
    std::shared_ptr<const HudBank> shared_bank() const { return {resources_, &resources_->bank}; }
    void present(const HudPage& page,CampaignPresentation* campaign=nullptr);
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
    void prepare_background();
    unsigned contrastRamp_=1, brightness_=100;
    std::map<int,HudScreen> screens_;
    std::vector<std::uint8_t> pageIndices_;
    std::vector<std::uint32_t> pagePixels_;
    std::array<std::uint32_t,256> pagePalette_{};
    std::optional<std::uint64_t> pageGeneration_;
    std::size_t drawingCount_{};
    std::array<int,3> face_{-1,0,0};
    unsigned light_{};
    bool showingPage_{}, fadingOut_{};
    const std::vector<std::uint32_t>* campaignPixels_{};
    const vortex::ChannelTables* channels_{};
    const auto& overlay() const { return campaignPixels_ ? *campaignPixels_ : showingPage_ ? pagePixels_ : layer_; }
    vortex::OverlayLayout layout_;
    vortex::OverlayCoordinates coordinates_;
    std::shared_ptr<const HudResources> resources_;
    std::array<std::uint32_t,256> palette_{};
    HudInstruments instruments_;
    std::vector<std::uint32_t> layer_, background_, output_;
    std::vector<int> margins_;
};
}
