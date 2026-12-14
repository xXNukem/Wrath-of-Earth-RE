#pragma once
#include "resources/campaign_strip.h"
#include "resources/defeat_page.h"
#include "resources/rsc_archive.h"
#include "resources/sound.h"

#include <vortex/core/graphics/frame_operations.h>
#include <vortex/core/timeline.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace woe {
struct HudResources;
namespace presentation_detail {
// The page and campaign fades each keep their own fractional retrace phase.
inline bool sample_retrace(vortex::FractionalFrames& phase) {
    constexpr unsigned pitHz = 1193182, irqDivisor = 4659, refreshHz = 60;
    return phase.sample(refreshHz * irqDivisor, pitHz).has_value();
}
}

class CampaignPresentation {
public:
    // The HUD session keeps the archive and both immutable resources alive
    // through playback, including deferred scroll and defeat transitions.
    CampaignPresentation(RscArchive& archive,const std::array<Rgb,256>& palette,const DefeatGraphics& defeat,
                         const HudResources* hud = nullptr)
        : archive_(archive),scrollPalette_(palette),defeatGraphics_(defeat),hud_(hud) {}
    SoundSink onSound;
    void movie(unsigned name,unsigned ticks);
    void scroll(bool credits);
    void flash();
    void start_defeat();
    bool frame_pending() const { return playback_.pending(); }
    bool display_paced() const { return paced_; }
    void presented() { playback_.presented(); }
    void reveal() { fade(Stage::arrival); }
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
    enum class Stage { idle, arrival, lead, brighten, movie, scroll, tail, white, black, blackEndpoint,
                       exitBlack, defeatIn, defeatFrames, defeatWait, defeatOut };
    vortex::StageSequence<Stage,std::uint64_t> playback_{Stage::idle};
    RscArchive& archive_;
    const std::array<Rgb,256>& scrollPalette_;
    const DefeatGraphics& defeatGraphics_;
    const HudResources* hud_;
    unsigned frame_{};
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
    void begin_movie();
    void advance_defeat();
    void finish_fade(Stage stage, std::uint64_t age);
    std::vector<Sound> movieSounds_;
    std::size_t soundFrame_{};
    bool next_frame();
    void advance_strip();
    void fade(Stage);
    void color_step(unsigned step);
};
}
