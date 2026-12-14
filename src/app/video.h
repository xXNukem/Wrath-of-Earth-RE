#pragma once

#include "app/video_settings.h"

#include <vortex/input/sdl_input.h>
#include <vortex/platform/sdl_presentation.h>
#ifdef WOE_GPU
#include <vortex/gpu/overlay_pass.h>
#endif

#include <memory>
#include <vector>

namespace woe {
struct LaunchOptions;
struct PlayLevel;
class Helmet;

// Renderer-specific objects die before the display. Campaign and audio are
// independent, and only the scene's GPU resources depend on a backend change.
class Video {
public:
    Video(const LaunchOptions&,VideoSettings&);
    void apply(VideoSettings&,vortex::input::SDLInput&,Helmet&,PlayLevel*);
    void start(PlayLevel&,VideoSettings&,bool direct);
    SDL_Renderer* renderer() const { return display_.renderer(); }
    SDL_Window* window() const { return display_.window(); }
    const Viewport& view() const { return frames_.view; }
    int width() const { return frames_.output.texture()->w; }
    int height() const { return frames_.output.texture()->h; }
    bool gpu() const { return gpu_; }
    SDL_FPoint motion_scale() const;
    vortex::presentation::FrameTarget& output() { return frames_.output; }
    bool page(const std::vector<std::uint32_t>&);
#ifdef WOE_GPU
    SDL_GPUTexture* world() const { return frames_.world.gpuTexture(); }
    vortex::gpu::OverlayPass& overlay() { return *frames_.overlay; }
#endif
private:
    struct Frames {
        Viewport view;
        vortex::presentation::FrameTarget output,page;
#ifdef WOE_GPU
        vortex::presentation::FrameTarget world;
        std::unique_ptr<vortex::gpu::OverlayPass> overlay;
#endif
        void prepare(SDL_Renderer*,const Viewport&,bool gpu,bool worldOnly);
    };
    void open(const LaunchOptions&,VideoSettings&,bool gpu,SDL_Window* previous=nullptr);
    void attach(PlayLevel&) const;
    vortex::presentation::Display display_;
    Frames frames_;
    bool gpu_{},worldOnly_{};
    VideoSettings applied_;
    Video()=default;
};
}
