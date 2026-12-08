#include <vortex/platform/sdl_presentation.h>
#include "geometry/viewport.h"
#include "app/play_input.h"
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

int run(int scale,bool gpu, woe::Shading shading, bool single_frame, unsigned threads, const char* capture, std::optional<woe::CameraPose> pose)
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
    auto assets = LevelAssets::load("original");
    LevelRenderer scene(assets, threads,scale);

#ifdef WOE_GPU
    SDL_GPUTexture* target=nullptr;
    if (gpu) {
        target=static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(SDL_GetTextureProperties(texture.get()),
                                            SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
        if (!target) return fail("GPU color target");
        scene.initialize_gpu(vortex::gpu::presenterDevice(renderer.get()));
    }
#endif
    using vortex::input::SDLInput;
    SDLInput input(window.get(),{SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D,
                   SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT,
                   SDL_SCANCODE_ESCAPE,SDL_SCANCODE_SPACE},0);
    PlaySimulation simulation(pose.value_or(initial_camera_pose(assets.level)),assets.level,assets.camera);
    bool active=false;
    if (!single_frame) SDL_SetRenderVSync(renderer.get(),1);
    while (true) {
        if (!single_frame) {
            simulation.set_door_target(scene.door_target());
            const auto result = update_play_input(input, simulation, active);
            if (result == InputResult::quit) return 0;
            if (result == InputResult::capture_failed) return fail("Mouse capture");
            pose=simulation.pose();
        }
#ifdef WOE_GPU
        if (gpu) {
            if (!SDL_FlushRenderer(renderer.get())) return fail("GPU synchronization");
            scene.render_gpu(target,pose,shading);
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
            auto pixels = scene.render(pose, shading).pixels;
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
    std::optional<woe::CameraPose> pose;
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
            if (name == "initial") pose.reset();
            else if (name == "door-vertical") pose = woe::CameraPose{0x128000,0x378000,0x400};
            else if (name == "door-lateral") pose = woe::CameraPose{0x128000,0x418000,0xc00};
            else if (name == "79.5,3.5") pose = woe::CameraPose{0x4f8000,0x038000,1024};
            else if (name == "25.5,19.5") pose = woe::CameraPose{0x198000,0x138000,1024};
            else { SDL_Log("Unknown level-000 pose"); return 1; }
        }
        else if (arg == "--capture" && i + 1 < argc) capture = argv[++i];
        else { SDL_Log("Usage: WrathOfEarthRE [--pose initial|79.5,3.5|25.5,19.5|door-vertical|door-lateral] [--scale 1..5] [--serial] [--unshaded] [--gpu] [--smoke-test] [--capture file.bmp]"); return 1; }
    }
    int result = 1;
    try { result = run(scale,gpu, shading, single, threads, capture, pose); }
    catch (const std::exception& e) { SDL_Log("%s", e.what()); }
    SDL_Quit();
    return result;
}
