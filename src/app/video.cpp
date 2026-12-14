#include "app/video.h"
#include "app/launch.h"
#include "app/play_level.h"

#include <SDL3/SDL.h>
#ifdef WOE_GPU
#include <vortex/gpu/presenter.h>
#endif

#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>

namespace woe {
namespace {
namespace presentation=vortex::presentation;

void check(bool success) {
    if (!success) throw std::runtime_error(SDL_GetError());
}

bool wants_gpu(const VideoSettings& settings) {
#ifdef WOE_GPU
    return settings.automatic || settings.gpu;
#else
    (void)settings;
    return false;
#endif
}

Viewport projection(SDL_Window* window,VideoSettings& settings) {
    const auto monitor=presentation::displayInfo(window,{640,480});
    const auto modes=settings.modes(monitor.desktop,monitor.maximum);
    if (settings.scale>modes[modes.size()-2]) settings.scale=modes[modes.size()-2];
    return settings.projection(monitor.desktop,monitor.maximum);
}

void synchronize(SDL_Renderer* renderer,VideoSettings& settings) {
    const auto sync=presentation::changeSync(renderer,settings.vsync ? 1 : 0);
    if (!sync.accepted() && !sync.interval) SDL_Log("VSync unavailable: %s",SDL_GetError());
    settings.vsync=sync.interval.value_or(sync.applied && settings.vsync)!=0;
}
}

void Video::Frames::prepare(SDL_Renderer* renderer,const Viewport& requested,bool gpu,bool worldOnly) {
    using presentation::FrameSource;
    view=requested;
    const auto layout=Helmet::layout(view);
    const int w=worldOnly ? view.width() : layout.width;
    const int h=worldOnly ? view.height() : layout.height;
    check(output.prepare(renderer,w,h,gpu ? FrameSource::Gpu : FrameSource::Static,std::nullopt));
#ifdef WOE_GPU
    if (gpu && !worldOnly) {
        check(world.prepare(renderer,view.width(),view.height(),FrameSource::Gpu));
        overlay=std::make_unique<vortex::gpu::OverlayPass>(vortex::gpu::presenterDevice(renderer));
        check(overlay->initialize());
    }
#endif
    check(presentation::logicalCanvas(renderer,w,h));
}

void Video::open(const LaunchOptions& options,VideoSettings& settings,bool gpu,SDL_Window* previous) {
    worldOnly_=options.worldOnly;
    gpu_=gpu;
    const int w=worldOnly_ ? scene_width*3 : 640;
    const int h=worldOnly_ ? scene_height*3 : 480;
    check(display_.open({"Wrath of Earth RE",w,h,SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY},
        [gpu](SDL_Window* window) {
#ifdef WOE_GPU
            if (gpu) return vortex::gpu::createPresenter(window,SDL_GPU_SHADERFORMAT_MSL |
                    SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL);
#else
            (void)gpu;
#endif
            return SDL_CreateRenderer(window,nullptr);
        }));
    if (previous) {
        int x,y;
        if (SDL_GetWindowPosition(previous,&x,&y)) SDL_SetWindowPosition(window(),x,y);
    }
    const auto requested=options.direct ? Viewport(options.scale) : projection(window(),settings);
    if (!options.direct && !settings.fullscreen) {
        const int rows=requested.tables ? requested.canvasRows : 240;
        const int columns=requested.tables ? requested.columns : 320;
        check(SDL_SetWindowSize(window(),columns*h/rows,h));
    }
    if (!options.direct && settings.fullscreen) check(SDL_SetWindowFullscreen(window(),true));
    if (!options.direct && settings.fullscreen) check(SDL_SyncWindow(window()));
    frames_.prepare(renderer(),requested,gpu_,worldOnly_);
    if (!options.singleFrame) synchronize(renderer(),settings);
    applied_=settings;
}

Video::Video(const LaunchOptions& options,VideoSettings& settings) {
    try {
        open(options,settings,options.direct ? options.gpu : wants_gpu(settings));
    } catch (const std::exception& error) {
        if (options.direct) throw;
        SDL_Log("Video unavailable: %s. Trying CPU.",error.what());
        frames_=Frames();
        display_.close();
        settings.gpu=false;
        try {
            open(options,settings,false);
        } catch (const std::exception&) {
            frames_=Frames();
            display_.close();
            settings=VideoSettings{};
            open(options,settings,false);
        }
    }
}

void Video::attach(PlayLevel& level) const {
    level.scene.configure(view());
#ifdef WOE_GPU
    level.scene.initialize_gpu(gpu_ ? vortex::gpu::presenterDevice(renderer()) : nullptr);
#endif
}

void Video::start(PlayLevel& level,VideoSettings& settings,bool direct) {
    try {
        attach(level);
    } catch (const std::exception& e) {
        if (direct || !gpu_) throw;
        // A presenter can work even when this level's atlas cannot be
        // allocated. Keep the existing SDL window, input and menu textures.
        SDL_Log("GPU scene unavailable: %s. Using CPU.",e.what());
        Frames next;
        next.prepare(renderer(),view(),false,false);
        frames_=std::move(next);
        gpu_=false;
        settings.gpu=false;
        applied_=settings;
        attach(level);
    }
}

void Video::apply(VideoSettings& settings,vortex::input::SDLInput& input,Helmet& helmet,PlayLevel* level) {
    try {
        if (wants_gpu(settings)!=gpu_) {
            Video next;
            next.open(LaunchOptions{},settings,wants_gpu(settings),window());
            if (level) next.attach(*level);
            input.rebindWindow(next.window());
            // Retire textures before the old renderer and its device.
            frames_=std::move(next.frames_);
            display_=std::move(next.display_);
            gpu_=next.gpu_;
        } else {
            Frames next;
            const auto requested=projection(window(),settings);
            next.prepare(renderer(),requested,gpu_,false);
            if (level) level->scene.configure(requested);
            if (settings.fullscreen!=applied_.fullscreen) {
                check(SDL_SetWindowFullscreen(window(),settings.fullscreen));
                check(SDL_SyncWindow(window()));
            }
            if (!settings.fullscreen && settings.aspect!=applied_.aspect) {
                int w,h;
                if (SDL_GetWindowSize(window(),&w,&h))
                    check(SDL_SetWindowSize(window(),h*next.output.texture()->w/next.output.texture()->h,h));
            }
            synchronize(renderer(),settings);
            frames_=std::move(next);
        }
        applied_=settings;
    } catch (...) {
        settings=applied_;
        presentation::logicalCanvas(renderer(),width(),height());
        SDL_SetWindowFullscreen(window(),settings.fullscreen);
        if (level) level->scene.configure(view());
        throw;
    }
    helmet.configure(view());
    if (level) level->frame={};
    // Discard the pointer warp produced by a fullscreen / display switch.
    SDL_PumpEvents();
    vortex::input::resetKeyboard(vortex::input::Discard::keysAndPointer);
    input.invalidateContext();
}

SDL_FPoint Video::motion_scale() const {
    // Relative coordinates refer to the central 320x240 instrument canvas.
    return vortex::input::relativeMotionScale(worldOnly_ ? nullptr : renderer(),height(),height(),240,240);
}

bool Video::page(const std::vector<std::uint32_t>& pixels) {
    presentation::RenderState guard(renderer());
    return frames_.page.prepareLogical(renderer(),320,240) && frames_.page.present(&pixels);
}
}
