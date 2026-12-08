#include <vortex/platform/sdl_presentation.h>
#include "geometry/viewport.h"
#include "app/play_input.h"
#include "app/test_poses.h"
#include "render/level_renderer.h"
#include "render/level_assets.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#ifdef WOE_GPU
#include <vortex/gpu/presenter.h>
#endif

#include <memory>
#include <string_view>

namespace {
int fail(const char* operation)
{
    SDL_Log("%s failed: %s", operation, SDL_GetError());
    return 1;
}

// Renderer and simulation borrow from the same resident level until the next level request.
struct PlayLevel {
    woe::LevelAssets assets;
    woe::LevelRenderer scene;
    woe::PlaySimulation simulation;

    PlayLevel(unsigned number, std::optional<woe::CameraPose> start, unsigned threads, int scale)
        : assets(woe::LevelAssets::load("original", number)), scene(assets, threads, scale),
          simulation(start.value_or(assets.level.start_pose()), assets.level, assets.camera) {}
};

int run(int scale,bool gpu, woe::Shading shading, bool single_frame, unsigned threads, const char* capture, std::vector<woe::CameraPose> poses)
{
    using namespace woe;
    const Viewport view(scale);
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Wrath of Earth RE", scene_width * 3, scene_height * 3,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window) return fail("SDL_CreateWindow");
    SDL_Renderer* presentation=nullptr;
#ifdef WOE_GPU
    if (gpu)
        presentation=vortex::gpu::createPresenter(window.get(),SDL_GPU_SHADERFORMAT_MSL |
                    SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL);
    else
#endif
        presentation=SDL_CreateRenderer(window.get(),nullptr);
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        presentation, SDL_DestroyRenderer);
    if (!renderer) return fail("SDL_CreateRenderer");
    if (!SDL_SetRenderLogicalPresentation(renderer.get(), view.width(), view.height(),
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX))
        return fail("SDL_SetRenderLogicalPresentation");

    auto texture=vortex::presentation::createFrameTexture(renderer.get(),view.width(),view.height(),
        gpu ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGBA8888,
        gpu ? SDL_TEXTUREACCESS_TARGET : SDL_TEXTUREACCESS_STATIC, SDL_SCALEMODE_NEAREST,std::nullopt);
    if (!texture) return fail("SDL_CreateTexture");

#ifdef WOE_GPU
    SDL_GPUTexture* target=nullptr;
    if (gpu) {
        target=static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(SDL_GetTextureProperties(texture.get()),
                                            SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
        if (!target) return fail("GPU color target");
    }
#endif
    using vortex::input::SDLInput;
    SDLInput input(window.get(),{SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D,
                   SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT,
                   SDL_SCANCODE_ESCAPE,SDL_SCANCODE_SPACE},0);
    const auto enterLevel = [&](unsigned number, std::optional<CameraPose> start) {
        auto level = std::make_unique<PlayLevel>(number, start, threads, scale);
#ifdef WOE_GPU
        if (gpu) level->scene.initialize_gpu(vortex::gpu::presenterDevice(renderer.get()));
#endif
        return level;
    };
    std::size_t waypoint = 0;
    auto level = enterLevel(0, poses.empty() ? std::optional<CameraPose>{} : poses.front());
    bool active=false;
    if (!single_frame) SDL_SetRenderVSync(renderer.get(),1);
    while (true) {
        if (!single_frame) {
            auto& simulation = level->simulation;
            simulation.set_use_targets(level->scene.use_targets());
            const auto result = update_play_input(input, simulation, active, poses.size() > 1);
            if (result == InputResult::quit) return 0;
            if (result == InputResult::capture_failed) return fail("Mouse capture");
            if (const auto next = level->assets.level.requested_level()) {
                poses.clear();
                level = enterLevel(*next, {});
                active = false;
            } else if (result == InputResult::next_pose) {
                waypoint = (waypoint + 1) % poses.size();
                simulation.relocate(poses[waypoint], SDL_GetTicksNS());
            }
        }
        const auto pose = level->simulation.pose();
#ifdef WOE_GPU
        if (gpu) {
            if (!SDL_FlushRenderer(renderer.get())) return fail("GPU synchronization");
            level->scene.render_gpu(target,pose,shading);
            if (capture) {
                if (!SDL_SetRenderTarget(renderer.get(),texture.get())) return fail("GPU capture target");
                std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> raw(
                    SDL_RenderReadPixels(renderer.get(),nullptr),SDL_DestroySurface);
                if (!SDL_SetRenderTarget(renderer.get(),nullptr) || !raw) return fail("GPU readback");
                std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> rgba(
                    SDL_ConvertSurface(raw.get(),SDL_PIXELFORMAT_RGBA8888),SDL_DestroySurface);
                if (!rgba || !SDL_SaveBMP(rgba.get(),capture)) return fail("GPU capture");
                capture=nullptr;
            }
        } else
#endif
        {
            auto pixels = level->scene.render(pose, shading).pixels;
            if (capture) {
                std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
                    SDL_CreateSurfaceFrom(view.width(), view.height(), SDL_PIXELFORMAT_RGBA8888,
                                          pixels.data(), view.width() * 4),
                    SDL_DestroySurface);
                if (!surface || !SDL_SaveBMP(surface.get(), capture)) return fail("Frame capture");
                capture = nullptr;
            }
            if (!SDL_RenderClear(renderer.get()) || !vortex::presentation::drawFrame(renderer.get(),texture.get(),pixels.data(),view.width()*sizeof(pixels[0])))
                return fail("Scene texture update");
        }
        if ((gpu && (!SDL_RenderClear(renderer.get()) ||
            !SDL_RenderTexture(renderer.get(), texture.get(), nullptr, nullptr))) ||
            !SDL_RenderPresent(renderer.get()))
            return fail("Frame presentation");
        if (single_frame) return 0;

    }
}
}

int main(int argc, char** argv)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("SDL_Init");
    bool single = false, gpu = false;
    auto shading = woe::Shading::original_static;
    unsigned threads = 0;
    int scale=1;
    std::vector<woe::CameraPose> poses;
    const char* capture = nullptr;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke-test") single = true;
#ifdef WOE_GPU
        else if (arg == "--gpu") gpu=true;
#endif
        else if (arg == "--scale" && i+1<argc) {
            const std::string_view value(argv[++i]);
            if (value.size()!=1 || value[0]<'1' || value[0]>'5') {
                SDL_Log("Expected --scale 1 through 5"); return 1;
            }
            scale=value[0]-'0';
        }
        else if (arg == "--unshaded") shading = woe::Shading::unshaded;
        else if (arg == "--serial") threads = 1;
        else if (arg == "--pose" && i + 1 < argc) {
            const std::string_view name(argv[++i]);
            poses = woe::test_poses(name);
            if (poses.empty() && name != "initial") { SDL_Log("Unknown level-000 pose"); return 1; }
        }
        else if (arg == "--capture" && i + 1 < argc) capture = argv[++i];
        else { SDL_Log("Usage: WrathOfEarthRE [--pose initial|79.5,3.5|25.5,19.5|door-vertical|door-lateral|switch|field|controls] [--scale 1..5] [--serial] [--unshaded] [--gpu] [--smoke-test] [--capture file.bmp]"); return 1; }
    }
    int result = 1;
    try { result = run(scale,gpu, shading, single, threads, capture, poses); }
    catch (const std::exception& e) { SDL_Log("%s", e.what()); }
    SDL_Quit();
    return result;
}
