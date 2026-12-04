#include "game/viewport.h"
#include "integration/scene_frame.h"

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

int run(bool single_frame)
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
    const auto pixels = make_scene_frame();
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
    const int result = run(argc == 2 && std::string_view(argv[1]) == "--smoke-test");
    SDL_Quit();
    return result;
}
