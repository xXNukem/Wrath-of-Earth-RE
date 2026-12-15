#include "app/video_profile.h"
#include "app/video.h"

#include <SDL3/SDL.h>
#include <ostream>

#include <algorithm>

namespace woe {
void VideoProfile::begin(std::uint64_t ticks) {
    if (!active()) {
        if (start_) *this = VideoProfile(log_);
        return;
    }
    start_ = SDL_GetTicksNS();
    if (!frames_) ticks_ = ticks;
    scene_ = {};
    swapMs_ = -1;
}

void VideoProfile::before_world() { if (start_) world_ = SDL_GetTicksNS(); }
void VideoProfile::after_sync() { if (start_) synced_ = SDL_GetTicksNS(); }
void VideoProfile::before_hud() { if (start_) hud_ = SDL_GetTicksNS(); }
void VideoProfile::before_present() { if (start_) present_ = SDL_GetTicksNS(); }

void VideoProfile::finish(const Video& video, unsigned threads, std::uint64_t ticks,
                          CameraPose pose, CameraPose camera) {
    if (!start_) return;
    const auto now = SDL_GetTicksNS();
    input_ += (world_-start_)*1e-6;
    sum_.prepareMs += scene_.prepareMs;
    sum_.renderMs += scene_.renderMs;
    sum_.targetsMs += scene_.targetsMs;
    hudMs_ += (present_-hud_)*1e-6;
    presentMs_ += (now-present_)*1e-6;
    const double frameMs = (now-(last_ ? last_ : start_))*1e-6;
    last_ = now;
    elapsed_ += frameMs;
    if (log_) {
        *log_ << now << ',' << video.driver().api << ',' << (video.gpu() ? "GPU" : "CPU")
              << ',' << threads << ',' << visible << ',' << ticks
              << ',' << pose.x << ',' << pose.y << ',' << pose.heading
              << ',' << camera.x << ',' << camera.y << ',' << camera.heading
              << ',' << frameMs << ',' << (world_-start_)*1e-6 << ',' << (synced_-world_)*1e-6
              << ',' << scene_.prepareMs << ',' << scene_.renderMs << ',' << scene_.targetsMs
              << ',' << (present_-hud_)*1e-6 << ',' << (now-present_)*1e-6 << ',' << swapMs_ << '\n';
    }
    ++frames_;
    if (elapsed_ < 500) return;
    total_ += elapsed_;
    count_ += frames_;
    auto* renderer = video.renderer();
    const auto driver=video.driver();
    int width=0, height=0;
    SDL_GetRenderOutputSize(renderer,&width,&height);
    const auto interval = vortex::presentation::syncInterval(renderer);
    const auto n = double(frames_);
    auto line = [&](int i,const char* fmt,auto... args) {
        SDL_snprintf(lines_[i].data(),lines_[i].size(),fmt,args...);
    };
    line(0,"FPS %.1f  avg %.1f  %.2f ms  sim %.1f Hz",n*1000/elapsed_,count_*1000/total_,
         elapsed_/n,ticks>=ticks_ ? (ticks-ticks_)*250./elapsed_ : 0.);
    line(1,"%s / %s  VSync %d  threads %u",video.gpu() ? "GPU" : "CPU",driver.api,interval.value_or(-1),threads);
    line(2,"%.48s",driver.device);
    line(3,"World %dx%d  HUD %dx%d  out %dx%d",video.view().width(),video.view().height(),
         video.width(),video.height(),width,height);
    line(4,"CPU ms  input+sim %.2f  prep %.2f  DOS %.2f",input_/n,sum_.prepareMs/n,sum_.targetsMs/n);
    line(5,"%s %.2f  HUD %.2f  present %.2f",video.gpu() ? "Record+submit" : "CPU raster",
         sum_.renderMs/n,hudMs_/n,presentMs_/n);
    if (log_) log_->flush();
    frames_ = 0;
    elapsed_ = input_ = hudMs_ = presentMs_ = 0;
    sum_ = {};
}

bool VideoProfile::draw(const Video& video) const {
    if (!lines_[0][0]) return true;
    auto* renderer = video.renderer();
    vortex::presentation::RenderState restore(renderer);
    int w,h;
    if (!SDL_GetRenderOutputSize(renderer,&w,&h)) return false;
    const float scale = std::min(w/408.f,float(std::max(1,h/480)));
    const SDL_FRect background{4,4,400,58};
    if (!(SDL_SetRenderLogicalPresentation(renderer,0,0,SDL_LOGICAL_PRESENTATION_DISABLED) &&
           SDL_SetRenderScale(renderer,scale,scale) &&
           SDL_SetRenderDrawColor(renderer,12,18,24,255) && SDL_RenderFillRect(renderer,&background) &&
           SDL_SetRenderDrawColor(renderer,192,255,220,255))) return false;
    for (unsigned i=0;i<lines_.size();++i)
        if (!SDL_RenderDebugText(renderer,9,9.f+9*i,lines_[i].data())) return false;
    return restore.restore();
}
}
