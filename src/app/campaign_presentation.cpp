#include "app/campaign_presentation.h"
#include "render/dac_fade.h"
#include <vortex/core/graphics/indexed_blit.h>
#include <stdexcept>

namespace woe {
void CampaignPresentation::reset() {
    stage_=Stage::idle;
    black_=transformed_=paced_=pending_=false;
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
    dirty_=paced_=pending_=true;
    transformed_=false;
    stage_=Stage::exitBlack;
    retraces_=clock_=0;
    if (!black_) color_step(0);
}

void CampaignPresentation::fade(Stage stage) {
    stage_=stage;
    retraces_=clock_=0;
    color_step(0);
}
void CampaignPresentation::color_step(unsigned step) {
    transformed_=true;
    pending_=paced_;
    for (unsigned i=0;i<256;++i) {
        const unsigned dac=i>>2;
        unsigned value;
        switch (stage_) {
        case Stage::white: value=dac+dac_step<25>(63-dac,step); break;
        case Stage::black: value=63-dac_step<25>(63,step); break;
        case Stage::defeatIn: value=dac_step<25>(dac,step); break;
        case Stage::brighten: value=dac_step<33>(dac,step); break;
        default: value=dac-dac_step<25>(dac,step); break;
        }
        const unsigned rgb=(value<<2)|(value>>4);
        for (unsigned c=0;c<3;++c) channels_[c][i]=rgb<<(24-8*c);
    }
}

void CampaignPresentation::begin_content() {
    strip_.emplace(archive_.read(name_),scrolling_,scrollPalette_);
    black_=transformed_=skip_=false;
    dirty_=true;
    age_=clock_=retraces_=0;
    if (scrolling_) {
        stage_=Stage::scroll;
        if (!strip_->next()) fade(Stage::tail);
    } else {
        next_movie();
        if (stage_==Stage::movie && strip_->palette_changed()) fade(Stage::brighten);
    }
}
void CampaignPresentation::next_movie() {
    if (skip_ || !strip_->next()) { fade(Stage::tail); return; }
    stage_=Stage::movie;
    age_=0;
    frameInterval_={};
    dirty_=true;
}
void CampaignPresentation::skip() {
    if (stage_==Stage::brighten || stage_==Stage::movie || stage_==Stage::scroll ||
        stage_==Stage::defeatFrames || stage_==Stage::defeatWait) skip_=true;
}
void CampaignPresentation::tick() {
    if (!active() || pending_) return;
    if (stage_==Stage::exitBlack && retraces_==24 && !black_) {
        black_=dirty_=pending_=true;
        transformed_=false;
        return;
    }
    if (stage_==Stage::blackEndpoint) { stage_=Stage::idle; return; }
    if (stage_==Stage::defeatFrames || stage_==Stage::defeatWait) {
        if (skip_ || (stage_==Stage::defeatWait && ++age_>0x400)) {
            fade(Stage::defeatOut);
        } else if (stage_==Stage::defeatFrames && frameInterval_.advance(1,25)) {
            defeat_->advance();
            dirty_=pending_=true;
            if (defeat_->complete()) { stage_=Stage::defeatWait; age_=0; }
        }
        return;
    }
    // 3C34h publishes column 24 before 3C3Dh writes the endpoint without
    // waiting for another retrace. Only advance once the prior frame was sent.
    if (paced_ && retraces_==24 && stage_!=Stage::exitBlack) {
        if (stage_==Stage::white) { fade(Stage::black); return; }
        if (stage_==Stage::defeatIn) {
            stage_=Stage::defeatFrames;
            transformed_=skip_=false;
            pending_=true;
            frameInterval_={};
            return;
        }
        defeat_.reset();
        stage_=stage_==Stage::black ? Stage::blackEndpoint : Stage::idle;
        transformed_=false;
        dirty_=black_=pending_=true;
        return;
    }
    if (stage_==Stage::movie) {
        if (frameInterval_.advance(1,frameTicks_)) next_movie();
        return;
    }
    if (stage_==Stage::brighten) ++age_;
    clock_+=60*4659;
    if (clock_<1193182) return;
    clock_-=1193182;
    ++retraces_;
    if (stage_==Stage::exitBlack) {
        if (!black_) color_step(retraces_);
        if (retraces_==48) {
            defeat_.emplace(archive_,defeatGraphics_);
            black_=false;
            dirty_=true;
            fade(Stage::defeatIn);
        }
        return;
    }
    if (paced_) { color_step(retraces_); return; }
    if (stage_==Stage::scroll) {
        if (retraces_<frameTicks_) return;
        retraces_=0;
        if (skip_ || !strip_->next()) fade(Stage::tail);
        else dirty_=true;
        return;
    }
    const auto steps=stage_==Stage::brighten ? 33u : 25u;
    if (retraces_<steps-1) { color_step(retraces_); return; }
    switch (stage_) {
    case Stage::lead: begin_content(); break;
    case Stage::brighten:
        transformed_=false;
        stage_=Stage::movie;
        if (frameInterval_.advance(age_,frameTicks_)) next_movie();
        break;
    default:
        strip_.reset();
        black_=dirty_=true;
        transformed_=false;
        stage_=Stage::idle;
        break;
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
        const auto blit=[&](int source,int dest,int count) {
            if (count && !vortex::composeIndexed({indices.data(),w,h,colors.data()},w,
                {0,source,w,count},rgba_.data(),w,h,w,{0,dest,w,count}))
                throw std::logic_error("Invalid campaign page");
        };
        blit(row,0,h-row);
        blit(0,h-row,row);
    }
    dirty_=false;
    return rgba_;
}
}
