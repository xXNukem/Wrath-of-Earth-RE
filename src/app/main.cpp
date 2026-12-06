#include "game/viewport.h"
#include "game/primary_walls.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <memory>
#include <string_view>

namespace {
int fail(const char* operation)
{
    SDL_Log("%s failed: %s", operation, SDL_GetError());
    return 1;
}

int run(bool single_frame, unsigned threads, const char* capture, std::optional<woe::CameraPose> pose)
{
    using namespace woe;
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Wrath of Earth RE", scene_width * 3, scene_height * 3,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window) return fail("SDL_CreateWindow");
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateRenderer(window.get(), nullptr), SDL_DestroyRenderer);
    if (!renderer) return fail("SDL_CreateRenderer");
    if (!SDL_SetRenderLogicalPresentation(renderer.get(), scene_width, scene_height,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX))
        return fail("SDL_SetRenderLogicalPresentation");

    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> texture(
        SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC,
                          scene_width, scene_height), SDL_DestroyTexture);
    if (!texture) return fail("SDL_CreateTexture");
    auto pixels = render_level_zero("original", threads, pose).pixels;
    if (capture) {
        std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
            SDL_CreateSurfaceFrom(scene_width, scene_height, SDL_PIXELFORMAT_RGBA8888,
                                  pixels.data(), scene_width * 4),
            SDL_DestroySurface);
        if (!surface || !SDL_SaveBMP(surface.get(), capture)) return fail("Frame capture");
    }
    if (!SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_NEAREST) ||
        !SDL_UpdateTexture(texture.get(), nullptr, pixels.data(), scene_width * sizeof(pixels[0])))
        return fail("Scene texture setup");

    while (true) {
        if (!SDL_RenderClear(renderer.get()) ||
            !SDL_RenderTexture(renderer.get(), texture.get(), nullptr, nullptr) ||
            !SDL_RenderPresent(renderer.get()))
            return fail("Frame presentation");
        if (single_frame) return 0;
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) return fail("SDL_WaitEvent");
        do {
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                return 0;
        } while (SDL_PollEvent(&event));
    }
}
}

int main(int argc, char** argv)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("SDL_Init");
    bool single = false;
    unsigned threads = 0;
    std::optional<woe::CameraPose> pose;
    const char* capture = nullptr;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke-test") single = true;
        else if (arg == "--serial") threads = 1;
        else if (arg == "--pose" && i + 1 < argc) {
            const std::string_view name(argv[++i]);
            if (name == "initial") pose.reset();
            else if (name == "79.5,3.5") pose = woe::CameraPose{0x4f8000,0x038000,1024};
            else if (name == "25.5,19.5") pose = woe::CameraPose{0x198000,0x138000,1024};
            else { SDL_Log("Unknown level-000 pose"); return 1; }
        }
        else if (arg == "--capture" && i + 1 < argc) capture = argv[++i];
        else { SDL_Log("Usage: WrathOfEarthRE [--pose initial|79.5,3.5|25.5,19.5] [--serial] [--smoke-test] [--capture file.bmp]"); return 1; }
    }
    int result = 1;
    try { result = run(single, threads, capture, pose); }
    catch (const std::exception& e) { SDL_Log("%s", e.what()); }
    SDL_Quit();
    return result;
}
