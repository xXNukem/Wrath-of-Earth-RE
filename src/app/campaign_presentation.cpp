#include "app/campaign_presentation.h"
#include "resources/sound_bank.h"
#include "resources/hud_resources.h"
#include "localization/art.h"

#include <vortex/core/graphics/channel_fade.h>
#include <vortex/core/graphics/indexed_material.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace woe {
void CampaignPresentation::reset() {
    playback_.reset();
    black_=transformed_=paced_=false;
    strip_.reset();
    defeat_.reset();
}
void CampaignPresentation::start(std::string name,bool scrolling,unsigned interval) {
    name_=std::move(name);
    scrolling_=scrolling;
    frameTicks_=interval;
    skip_=false;
    fade(Stage::lead);
}
void CampaignPresentation::movie(unsigned name,unsigned ticks) {
    start({char(name&255),char(name>>8)},false,ticks);
}
void CampaignPresentation::scroll(bool credits) {
    start(credits ? "CREDITS.BIN" : "ENDGAME.BIN",true,credits ? 1 : 2);
}
void CampaignPresentation::flash() { name_.clear(); paced_=true; fade(Stage::white); }

void CampaignPresentation::start_defeat() {
    // 20BDh fades the current DAC. Following 2Ah the source is already black.
    dirty_=paced_=true;
    transformed_=false;
    playback_.start({{Stage::exitBlack,48}},Stage::idle);
    playback_.awaitPresentation();
    retraces_={};
    if (!black_) color_step(0);
}

void CampaignPresentation::fade(Stage stage) {
    if (stage == Stage::black) {
        playback_.start({{stage, 25}, {Stage::blackEndpoint, 1, vortex::StageGate::interval, 1}}, Stage::idle);
    } else {
        const unsigned unpacedFrames = stage == Stage::brighten ? 32 : 24;
        playback_.start({{stage, paced_ ? 25u : unpacedFrames}}, Stage::idle);
    }
    retraces_={};
    color_step(0);
}
void CampaignPresentation::color_step(unsigned step) {
    transformed_=true;
    if (paced_) playback_.awaitPresentation();
    channels_=vortex::makeChannelTables([&](unsigned,unsigned i) {
        const auto dac=vortex::channelLevel(std::uint8_t(i),vortex::ChannelEncoding::upperSixBits);
        unsigned value;
        switch (playback_.stage()) {
        case Stage::white: value=vortex::channelFade<25,63>(dac,63,step); break;
        case Stage::black: value=vortex::channelFade<25,63>(63,0,step); break;
        case Stage::arrival:
        case Stage::defeatIn: value=vortex::channelFade<25,63>(0,dac,step); break;
        case Stage::brighten: value=vortex::channelFade<33,63>(0,dac,step); break;
        default: value=vortex::channelFade<25,63>(dac,0,step); break;
        }
        return vortex::channelByte(value,vortex::ChannelEncoding::upperSixBits);
    });
}

void CampaignPresentation::begin_content() {
    frame_ = 0;
    localization::ScrollRows labels;
    if (scrolling_ && hud_ && hud_->language == Language::spanish)
        labels = localization::scroll(archive_,name_ == "CREDITS.BIN");
    strip_.emplace(archive_.read(name_),scrolling_,scrollPalette_,std::move(labels));
    movieSounds_.clear();
    soundFrame_ = 0;
    if (onSound && !scrolling_) movieSounds_ = read_movie_sounds(archive_, name_);
    black_=transformed_=skip_=false;
    dirty_=true;
    retraces_={};
    if (!next_frame()) { fade(Stage::tail); return; }
    if (scrolling_) playback_.start({{Stage::scroll,frameTicks_}},Stage::idle);
    else if (strip_->palette_changed()) fade(Stage::brighten);
    else begin_movie();
}
void CampaignPresentation::begin_movie() {
    playback_.start({{Stage::movie, 1, vortex::StageGate::interval, frameTicks_}}, Stage::idle);
}

bool CampaignPresentation::next_frame() {
    if (!strip_->next()) return false;
    ++frame_;
    if (soundFrame_ < movieSounds_.size()) {
        const auto cue = movieSounds_[soundFrame_++];
        if (cue.key && onSound) onSound(cue);
    }
    return true;
}

void CampaignPresentation::advance_strip() {
    if (skip_ || !next_frame()) { fade(Stage::tail); return; }
    playback_.restart();
    dirty_=true;
}
void CampaignPresentation::skip() {
    const auto stage=playback_.stage();
    if (stage==Stage::brighten || stage==Stage::movie || stage==Stage::scroll ||
        stage==Stage::defeatFrames || stage==Stage::defeatWait) skip_=true;
}
void CampaignPresentation::advance_defeat() {
    if (skip_) {
        fade(Stage::defeatOut);
        return;
    }
    const bool drawing = playback_.stage() == Stage::defeatFrames;
    const auto frame = playback_.frame();
    const auto change = playback_.advance(1);
    if (change.complete) {
        fade(Stage::defeatOut);
    } else if (drawing && change.advanced) {
        defeat_->draw_frame(frame);
        dirty_ = true;
        playback_.awaitPresentation();
    }
}

void CampaignPresentation::tick() {
    if (!active() || frame_pending()) return;
    const auto stage=playback_.stage();
    const auto frame=playback_.frame();
    if (stage==Stage::exitBlack && frame==24 && !black_) {
        black_=dirty_=true;
        playback_.awaitPresentation();
        transformed_=false;
        return;
    }
    if (stage == Stage::defeatFrames || stage == Stage::defeatWait) {
        advance_defeat();
        return;
    }
    if (stage==Stage::blackEndpoint || stage==Stage::movie) {
        if (playback_.advance(1).complete && stage==Stage::movie) advance_strip();
        return;
    }
    // 3C34h publishes column 24 before 3C3Dh writes the endpoint without
    // waiting for another retrace. Only the explicit presentation unlocks it.
    const bool endpoint=paced_ && frame==24 && stage!=Stage::exitBlack;
    const bool pulse=endpoint || presentation_detail::sample_retrace(retraces_);
    const auto age=playback_.time()+1;
    const auto change=playback_.advance(1,pulse);
    if (!change.advanced) return;
    if (stage==Stage::scroll) {
        if (change.complete) advance_strip();
    } else if (!change.entered) {
        if (stage!=Stage::exitBlack || !black_) color_step(playback_.frame());
    } else {
        finish_fade(stage, age);
    }
}

void CampaignPresentation::finish_fade(Stage stage, std::uint64_t age) {
    if (stage == Stage::arrival) {
        transformed_ = false;
    } else if (stage == Stage::exitBlack) {
        defeat_.emplace(archive_,defeatGraphics_);
        black_=false;
        dirty_=true;
        fade(Stage::defeatIn);
    } else if (stage==Stage::white) {
        fade(Stage::black);
    } else if (stage==Stage::defeatIn) {
        playback_.start({{Stage::defeatFrames,unsigned(defeatGraphics_.frames.size()),vortex::StageGate::interval,25},
                         {Stage::defeatWait,1,vortex::StageGate::interval,0x401}},Stage::idle);
        transformed_=skip_=false;
        playback_.awaitPresentation();
    } else if (paced_) {
        defeat_.reset();
        transformed_=false;
        dirty_=black_=true;
        playback_.awaitPresentation();
    } else if (stage==Stage::lead) {
        begin_content();
    } else if (stage==Stage::brighten) {
        transformed_=false;
        // The first movie interval includes time spent brightening the palette.
        begin_movie();
        if (playback_.advance(age).complete) advance_strip();
    } else {
        strip_.reset();
        black_=dirty_=true;
        transformed_=false;
    }
}
const std::vector<std::uint32_t>& CampaignPresentation::image() {
    if (!dirty_) return rgba_;
    constexpr int w=CampaignStrip::width,h=CampaignStrip::height;
    rgba_.resize(w*h);
    if (!strip_ && !defeat_) std::fill(rgba_.begin(),rgba_.end(),255u);
    else {
        const auto& indices=defeat_ ? defeat_->indices : strip_->indices();
        const auto& colors=defeat_ ? defeat_->colors : strip_->colors();
        const int row=defeat_ ? 0 : strip_->first_row();
        std::vector<std::uint8_t> localized;
        if (strip_ && name_ == "A9" && hud_ && hud_->language == Language::spanish) {
            localized = indices;
            localization::landing_display(*hud_,frame_,localized);
        }
        const auto& page = localized.empty() ? indices : localized;
        vortex::IndexedMaterial{page.data(),w,h,colors.data()}.writeScrolled(rgba_.data(),w,row);
    }
    dirty_=false;
    return rgba_;
}
}
