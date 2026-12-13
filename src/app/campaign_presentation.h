#pragma once
#include <vortex/core/timeline.h>
#include "resources/campaign_strip.h"
#include "resources/defeat_page.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/frame_operations.h>
#include <optional>

namespace woe {
class CampaignPresentation {
public:
    CampaignPresentation(RscArchive& archive,const std::array<Rgb,256>& palette,const DefeatGraphics& defeat)
        : archive_(archive),scrollPalette_(palette),defeatGraphics_(defeat) {}
    void movie(unsigned name,unsigned ticks);
    void scroll(bool credits);
    void flash();
    void start_defeat();
    bool frame_pending() const { return playback_.pending(); }
    bool display_paced() const { return paced_; }
    void presented() { playback_.presented(); }
    void fade_out() { fade(Stage::tail); }
    void tick();
    void skip();
    void reset();
    bool active() const { return playback_.playing(); }
    const std::string& resource_name() const { return name_; }
    bool has_image() const { return black_ || strip_.has_value() || defeat_.has_value(); }
    const std::vector<std::uint32_t>& image();
    const vortex::ChannelTables* transform() const { return transformed_ ? &channels_ : nullptr; }
private:
    enum class Stage { idle, lead, brighten, movie, scroll, tail, white, black, blackEndpoint,
                       exitBlack, defeatIn, defeatFrames, defeatWait, defeatOut };
    vortex::StageSequence<Stage,std::uint64_t> playback_{Stage::idle};
    RscArchive& archive_;
    const std::array<Rgb,256>& scrollPalette_;
    const DefeatGraphics& defeatGraphics_;
    std::optional<DefeatPage> defeat_;
    std::string name_;
    std::optional<CampaignStrip> strip_;
    std::vector<std::uint32_t> rgba_;
    vortex::ChannelTables channels_{};
    unsigned frameTicks_{};
    vortex::FractionalFrames retraces_;
    bool scrolling_{},skip_{},dirty_{},black_{},transformed_{},paced_{};
    void start(std::string name,bool scrolling,unsigned interval);
    void begin_content();
    void advance_strip();
    void fade(Stage);
    void color_step(unsigned step);
};
}
