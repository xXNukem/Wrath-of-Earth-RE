#include "app/video.h"

#include "app/launch.h"
#include "app/play_level.h"
#include "render/helmet.h"

#include <SDL3/SDL.h>
#ifdef WOE_GPU
#include <vortex/gpu/presenter.h>
#endif

#include <algorithm>
#include <cmath>
#include <exception>
#include <optional>
#include <stdexcept>
#include <utility>

namespace woe {
namespace {
namespace presentation = vortex::presentation;
using vortex::DisplayExtent;

void check(bool success) {
    if (!success) throw VideoError(SDL_GetError());
}

const char* requested_backend(const VideoSettings& settings) {
    return settings.automatic ? "Auto" : settings.gpu ? "GPU" : "CPU";
}

bool wants_gpu(const VideoSettings& settings) {
#ifdef WOE_GPU
    return settings.automatic || settings.gpu;
#else
    (void)settings;
    return false;
#endif
}

#if defined(SDL_PLATFORM_WINDOWS) && defined(WOE_GPU)
SDL_Renderer* windows_presenter(SDL_Window* window) {
    const auto create = [window] {
        return vortex::gpu::createPresenter(window, SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL);
    };
    // An explicit driver is a strict request. Otherwise follow SDL's order,
    // continuing if a driver passes its probe but cannot create the presenter.
    if (SDL_GetHint(SDL_HINT_GPU_DRIVER)) return create();
    const int count = SDL_GetNumGPUDrivers();
    if (count < 2) return create();
    struct ResetDriver {
        ~ResetDriver() { SDL_ResetHint(SDL_HINT_GPU_DRIVER); }
    } reset;
    for (int i = 0; i < count; ++i) {
        const auto* driver = SDL_GetGPUDriver(i);
        if (!driver || !SDL_SetHint(SDL_HINT_GPU_DRIVER, driver)) return nullptr;
        SDL_Log("SDL_GPU trying api=%s", driver);
        if (auto* renderer = create()) return renderer;
        SDL_Log("SDL_GPU presenter failed api=%s error=%s", driver, SDL_GetError());
    }
    return nullptr;
}

void report_device(SDL_Renderer* renderer) {
    auto* device = vortex::gpu::presenterDevice(renderer);
    if (!device) throw VideoError("Missing SDL_GPU device");
    const auto props = SDL_GetGPUDeviceProperties(device);
    const auto* version = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "unknown");
    const auto* api = SDL_GetGPUDeviceDriver(device);
    SDL_Log("SDL_GPU initialized api=%s device=%s driver=%s version=%s", api ? api : "unknown",
            SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown"),
            SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "unknown"),
            SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, version));
}
#endif

Viewport projection(const presentation::DisplayInfo& monitor, VideoSettings& settings) {
    const auto modes = settings.modes(monitor.drawable, monitor.maximum);
    settings.scale = std::min(settings.scale, modes[modes.size() - 2]);
    return settings.projection(monitor.drawable, monitor.maximum);
}

void synchronize(SDL_Renderer* renderer, VideoSettings& settings, bool strict) {
    const auto sync = presentation::changeSync(renderer, settings.vsync ? 1 : 0);
    if (!sync.accepted() || (sync.interval && *sync.interval != sync.requested)) {
        SDL_Log("VSync unavailable: %s", SDL_GetError());
        if (strict) throw VideoError("VSync");
    }
    settings.vsync = sync.interval.value_or(sync.applied && settings.vsync) != 0;
}

void fullscreen(SDL_Window* window, bool enabled) {
    check(SDL_SetWindowFullscreen(window, enabled) && SDL_SyncWindow(window));
    // Publish queued window events before inspecting the final fullscreen flag.
    SDL_PumpEvents();
    if (bool(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != enabled)
        throw VideoError("Fullscreen change rejected");
}

bool same_view(const Viewport& a, const Viewport& b) {
    return a.width() == b.width() && a.height() == b.height() && a.scale == b.scale &&
           a.canvasRows == b.canvasRows && a.focal == b.focal && a.helmetFrame == b.helmetFrame &&
           bool(a.tables) == bool(b.tables);
}
}

DisplayExtent Video::surface() const {
    DisplayExtent size;
    if (!SDL_GetRenderOutputSize(renderer(), &size.width, &size.height)) return {};
    return size;
}

bool Video::resized() const {
    const auto size = surface();
    return size.valid() && (size.width != surface_.width || size.height != surface_.height);
}

presentation::DisplayInfo Video::display_info() const {
    auto info = presentation::displayInfo(window(), {640, 480});
    const auto size = surface();
    if (size.valid()) info.drawable = size;
    if (!info.drawable.valid()) info.drawable = info.desktop;
    return info;
}

Video::Driver Video::driver() const {
    const char* api = SDL_GetRendererName(renderer());
    const char* deviceName = "unknown";
    const char* shader = "none";
#ifdef WOE_GPU
    if (auto* device = vortex::gpu::presenterDevice(renderer())) {
        api = SDL_GetGPUDeviceDriver(device);
        deviceName = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device),
                                           SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown");
        if (gpu_) {
            const auto formats = SDL_GetGPUShaderFormats(device);
            shader = formats & SDL_GPU_SHADERFORMAT_MSL ? "MSL" :
                     formats & SDL_GPU_SHADERFORMAT_DXIL ? "DXIL" : "SPIR-V";
        }
    }
#endif
    return {api ? api : "unknown",deviceName,shader};
}

void Video::report(bool attached) const {
    const auto [api,deviceName,shader]=driver();
    int w = 0, h = 0;
    SDL_GetWindowSize(window(), &w, &h);
    SDL_FRect rect{};
    SDL_GetRenderLogicalPresentationRect(renderer(), &rect);
    SDL_Log("Video %s selected=%s scene=%s api=%s device=%s shader=%s window=%dx%d "
            "world=%dx%d internal=%dx%d output=%dx%d viewport=%.1f,%.1f %.1fx%.1f "
            "fullscreen=%d vsync=%d aspect=%d fov=%d helmet=%d",
            attached ? "level" : "display", requested_backend(applied_),
            attached ? (gpu_ ? "GPU" : "CPU") : "pending", api ? api : "unknown",
            deviceName, shader, w, h, view().width(), view().height(), width(), height(),
            surface_.width, surface_.height, rect.x, rect.y, rect.w, rect.h, applied_.fullscreen,
            applied_.vsync, applied_.aspect, applied_.fov, applied_.helmetFrame);
}

#ifdef SDL_PLATFORM_WINDOWS
bool Video::verify_gpu_frame() const {
#ifdef WOE_GPU
    if (gpu_) {
        const auto* requested = SDL_GetHint(SDL_HINT_GPU_DRIVER);
        auto* device = vortex::gpu::presenterDevice(renderer());
        const auto* actual = device ? SDL_GetGPUDeviceDriver(device) : nullptr;
        if (!actual || (requested && SDL_strcasecmp(requested, actual) != 0)) {
            SDL_Log("GPU diagnostic result=failed reason=driver-mismatch api=%s", actual ? actual : "none");
            return false;
        }
        // Read the world before HUD composition, only in the one-shot probe.
        const auto frame = presentation::readFrame(renderer(), SDL_PIXELFORMAT_RGBA32, frames_.world.texture());
        if (!frame) {
            SDL_Log("GPU diagnostic result=failed reason=readback error=%s", SDL_GetError());
            return false;
        }
        if (frame->w != view().width() || frame->h != view().height()) {
            SDL_Log("GPU diagnostic result=failed reason=world-size readback=%dx%d", frame->w, frame->h);
            return false;
        }
        SDL_Log("GPU diagnostic result=ok scene=GPU api=%s readback=%dx%d", actual, frame->w, frame->h);
        return true;
    }
#endif
    SDL_Log("GPU diagnostic result=failed reason=CPU-fallback scene=CPU shaders=inactive");
    return false;
}
#endif

void Video::Frames::prepare(SDL_Renderer* renderer, const Viewport& requested, bool gpu, bool worldOnly) {
    using presentation::FrameSource;
    view = requested;
    const auto layout = Helmet::layout(view);
    const int w = worldOnly ? view.width() : layout.width;
    const int h = worldOnly ? view.height() : layout.height;
    check(output.prepare(renderer, w, h, gpu ? FrameSource::Gpu : FrameSource::Static, std::nullopt));
#ifdef WOE_GPU
    if (gpu && !worldOnly) {
        check(world.prepare(renderer, view.width(), view.height(), FrameSource::Gpu));
        overlay = std::make_unique<vortex::gpu::OverlayPass>(vortex::gpu::presenterDevice(renderer));
#ifdef SDL_PLATFORM_WINDOWS
        SDL_Log("GPU shaders overlay=initializing");
#endif
        check(overlay->initialize());
#ifdef SDL_PLATFORM_WINDOWS
        SDL_Log("GPU shaders overlay=ready");
#endif
    }
#endif
}

void Video::set_canvas(const Viewport& view, const VideoSettings& settings) {
    // Preserve the intended field of view even when the nearest even ray grid
    // differs by a column. SDL letterboxes only outside the selected aspect.
    const auto ratio = settings.aspect_extent(surface_);
    const auto height = Helmet::layout(view).height;
    const auto next = ratio.physical(std::max(1, height / ratio.height));
    check(presentation::logicalCanvas(renderer(), next.width, next.height));
    canvas_ = next;
}

void Video::open(const LaunchOptions& options, VideoSettings& settings, bool gpu, SDL_Window* previous) {
    worldOnly_ = options.worldOnly;
    gpu_ = gpu;
    int w = worldOnly_ ? scene_width * 3 : 640;
    int h = worldOnly_ ? scene_height * 3 : 480;
    if (previous && !settings.fullscreen) check(SDL_GetWindowSize(previous, &w, &h));
    check(display_.open({"Wrath of Earth RE", w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY},
        [gpu](SDL_Window* window) {
#ifdef WOE_GPU
            if (gpu) {
#ifdef __APPLE__
                return vortex::gpu::createPresenter(window, SDL_GPU_SHADERFORMAT_MSL);
#elif defined(SDL_PLATFORM_WINDOWS)
                return windows_presenter(window);
#else
                return vortex::gpu::createPresenter(window, SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL);
#endif
            }
#else
            (void)gpu;
#endif
            return SDL_CreateRenderer(window, nullptr);
        }));
#if defined(SDL_PLATFORM_WINDOWS) && defined(WOE_GPU)
    if (gpu) report_device(renderer());
#endif
    if (previous) {
        int x, y;
        if (SDL_GetWindowPosition(previous, &x, &y)) SDL_SetWindowPosition(window(), x, y);
    }
    if (!options.reference_video() && settings.fullscreen) {
        fullscreen(window(), true);
    } else if (!options.reference_video() && !previous) {
        const auto monitor = display_info();
        check(SDL_SetWindowSize(window(), int(std::lround(h * settings.ratio(monitor.desktop))), h));
        check(SDL_SyncWindow(window()));
    }
    const auto monitor = display_info();
    surface_ = monitor.drawable;
    const auto requested = options.reference_video() ? Viewport(options.scale) : projection(monitor, settings);
    frames_.prepare(renderer(), requested, gpu_, worldOnly_);
    if (options.reference_video()) {
        canvas_ = {width(), height()};
        check(presentation::logicalCanvas(renderer(), width(), height()));
    } else {
        check(page_.prepare(renderer(), 320, 240, presentation::FrameSource::Stream, std::nullopt));
        set_canvas(requested, settings);
    }
    if (options.singleFrame) settings.vsync = presentation::syncInterval(renderer()).value_or(0) != 0;
    else synchronize(renderer(), settings, previous != nullptr);
    applied_ = settings;
}

Video::Video(const LaunchOptions& options, VideoSettings& settings) {
    if (options.reference_video()) {
        settings.gpu = options.gpu;
        settings.automatic = false;
    }
    SDL_Log("Video requested=%s", requested_backend(settings));
#ifndef WOE_GPU
    if (options.reference_video() && options.gpu) throw VideoError("VORTEX_ENABLE_GPU=OFF");
    if (settings.gpu || settings.automatic) SDL_Log("CPU fallback: VORTEX_ENABLE_GPU=OFF");
    settings.gpu = false;
#endif
    const auto discard = [&] {
        page_.reset();
        frames_ = Frames();
        display_.close();
    };
    try {
        open(options, settings, wants_gpu(settings));
    } catch (const std::exception& error) {
        if (options.reference_video()) throw;
        SDL_Log("Video startup failed: %s. CPU fallback.", error.what());
        discard();
        settings.gpu = false;
        try {
            open(options, settings, false);
        } catch (const std::exception& retry) {
            SDL_Log("CPU startup failed: %s. Restoring defaults.", retry.what());
            discard();
            settings = VideoSettings{};
            open(options, settings, false);
        }
    }
    report(false);
}

void Video::attach(PlayLevel& level) const {
    level.scene.configure(view());
    level.set_dynamic_lighting(applied_.dynamicLighting);
#ifdef WOE_GPU
    auto* device = gpu_ ? vortex::gpu::presenterDevice(renderer()) : nullptr;
    if (gpu_ && !device) throw VideoError("Missing SDL_GPU device");
#ifdef SDL_PLATFORM_WINDOWS
    if (device) SDL_Log("GPU scene atlas+shaders=initializing");
#endif
    level.scene.initialize_gpu(device);
#ifdef SDL_PLATFORM_WINDOWS
    if (device) SDL_Log("GPU scene atlas=ready shaders=ready passes=horizontal,prepared");
#endif
#endif
}

void Video::start(PlayLevel& level, VideoSettings& settings, bool strict) {
    try {
        attach(level);
    } catch (const std::exception& e) {
        if (strict || !gpu_) throw;
        SDL_Log("CPU fallback: GPU scene initialization failed: %s", e.what());
        Frames next;
        next.prepare(renderer(), view(), false, false);
        frames_ = std::move(next);
        gpu_ = false;
        settings.gpu = false;
        applied_ = settings;
        attach(level);
    }
    report(true);
}

void Video::update_view(VideoSettings& settings, Helmet& helmet, PlayLevel* level) {
    const auto monitor = display_info();
    surface_ = monitor.drawable;
    const auto requested = projection(monitor, settings);
    if (same_view(requested, view())) {
        set_canvas(requested, settings);
        return;
    }
    const bool replace = requested.width() != view().width() || requested.height() != view().height() ||
                         requested.canvasRows != view().canvasRows || requested.scale != view().scale;
    Frames next;
    if (replace) next.prepare(renderer(), requested, gpu_, false);
    set_canvas(requested, settings);
    helmet.configure(requested);
    if (level) {
        level->scene.configure(requested);
        level->frame = {};
    }
    if (replace) frames_ = std::move(next);
    else frames_.view = requested;
}

void Video::apply(VideoSettings& settings, vortex::input::SDLInput& input, Helmet& helmet, PlayLevel* level) {
    const bool resize = resized();
    const bool changed = !(settings == applied_);
    if (!resize && !changed) return;
    if (changed) SDL_Log("Video change requested=%s", requested_backend(settings));
    const bool switchBackend = (settings.automatic != applied_.automatic || settings.gpu != applied_.gpu)
                                && wants_gpu(settings) != gpu_;
    const bool toggle = settings.fullscreen != applied_.fullscreen;
    const bool reshape = settings.aspect != applied_.aspect && settings.aspect != 3 && !settings.fullscreen;
    const auto oldCanvas = canvas_;
    int oldWidth = 0, oldHeight = 0;
    try {
        if (!settings.valid()) throw std::invalid_argument("Invalid video preferences");
        if (switchBackend) {
            Video next;
            next.open(LaunchOptions{}, settings, wants_gpu(settings), window());
            helmet.configure(next.view());
            if (level) next.attach(*level);
            input.rebindWindow(next.window());
            // Release every old texture before its renderer and device.
            page_ = std::move(next.page_);
            frames_ = std::move(next.frames_);
            display_ = std::move(next.display_);
            gpu_ = next.gpu_;
            canvas_ = next.canvas_;
            surface_ = next.surface_;
            if (level) level->frame = {};
        } else {
            if (toggle) fullscreen(window(), settings.fullscreen);
            if (reshape) {
                check(SDL_GetWindowSize(window(), &oldWidth, &oldHeight));
                check(SDL_SetWindowSize(window(), int(std::lround(oldHeight * settings.ratio({}))), oldHeight));
                check(SDL_SyncWindow(window()));
            }
            if (settings.vsync != applied_.vsync) synchronize(renderer(), settings, true);
            if (resize || toggle || settings.aspect != applied_.aspect || settings.scale != applied_.scale ||
                settings.fov != applied_.fov || settings.helmetFrame != applied_.helmetFrame)
                update_view(settings, helmet, level);
        }
        if (level && applied_.dynamicLighting != settings.dynamicLighting) {
            level->set_dynamic_lighting(settings.dynamicLighting);
            level->frame = {};
        }
        applied_ = settings;
    } catch (const std::exception& e) {
        SDL_Log("Video change failed: %s. Restoring %s.", e.what(), requested_backend(applied_));
        const bool syncChanged = settings.vsync != applied_.vsync;
        settings = applied_;
        if (oldWidth && oldHeight && !SDL_SetWindowSize(window(), oldWidth, oldHeight))
            SDL_Log("Window size recovery failed: %s", SDL_GetError());
        if (toggle && !SDL_SetWindowFullscreen(window(), applied_.fullscreen))
            SDL_Log("Fullscreen recovery failed: %s", SDL_GetError());
        if (oldWidth || toggle) {
            if (!SDL_SyncWindow(window())) SDL_Log("Window synchronization failed: %s", SDL_GetError());
            SDL_PumpEvents();
        }
        if (syncChanged && !presentation::changeSync(renderer(), applied_.vsync ? 1 : 0).accepted())
            SDL_Log("VSync recovery failed: %s", SDL_GetError());
        canvas_ = oldCanvas;
        surface_ = surface();
        if (!presentation::logicalCanvas(renderer(), canvas_.width, canvas_.height))
            SDL_Log("Presentation recovery failed: %s", SDL_GetError());
        helmet.configure(view());
        if (level) level->scene.configure(view());
        throw;
    }
    report(level != nullptr);
    if (toggle || switchBackend || reshape) {
        SDL_PumpEvents();
        vortex::input::resetKeyboard(vortex::input::Discard::keysAndPointer);
        input.invalidateContext();
    }
}

SDL_FPoint Video::motion_scale() const {
    return vortex::input::relativeMotionScale(worldOnly_ ? nullptr : renderer(),
                                               canvas_.height, canvas_.height, 240, 240);
}

bool Video::page(const std::vector<std::uint32_t>& pixels) {
    presentation::RenderState guard(renderer());
    return page_.prepareLogical(renderer(), 320, 240) && page_.present(&pixels);
}
}
