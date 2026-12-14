#include "app/author_intro.h"
#include "resources/rsc_archive.h"
#include "test_check.h"

#include <SDL3/SDL.h>
#include <vortex/input/sdl_input.h>
#include <vortex/platform/sdl_presentation.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

namespace {
using woe_test::require;
using vortex::presentation::Display;

Display display(int width, int height, const char* driver) {
    Display screen;
    require(screen.open({"WoE title check",width,height,SDL_WINDOW_HIDDEN},
        [&](SDL_Window* window){ return SDL_CreateRenderer(window,driver); }),SDL_GetError());
    return screen;
}

void frames(woe::RscArchive& archive, int width, int height, const std::filesystem::path& out,
            const char* driver) {
    auto screen = display(width,height,driver);
    auto* renderer = screen.renderer();
    const woe::AuthorIntro film(renderer,archive,width,height);
    const auto frame = [&](double time) {
        require(SDL_SetRenderDrawColor(renderer,0,0,0,255) && SDL_RenderClear(renderer) && film.draw(time),SDL_GetError());
        auto surface = vortex::presentation::readFrame(renderer);
        require(surface && surface->w == width && surface->h == height,"Frame dimensions");
        if (!out.empty()) {
            const auto path = out/(std::to_string(width)+"-"+std::to_string(int(100*time))+".png");
            require(SDL_SavePNG(surface.get(),path.string().c_str()),SDL_GetError());
        }
        std::uint64_t hash = 0;
        int left = width, top = height, right = 0, bottom = 0;
        int lime = 0;
        for (int y = 0; y < height; ++y) {
            const auto* row = static_cast<std::uint8_t*>(surface->pixels)+surface->pitch*y;
            for (int x = 0; x < width; ++x) {
                const auto* pixel = row+x*4;
                for (int c = 0; c < 3; ++c) hash = hash*257+pixel[c];
                if (y > height*.345 && y < height*.55 && pixel[1] > 170 && pixel[2] > 215) {
                    left = std::min(x,left);
                    top = std::min(y,top);
                    right = std::max(x,right);
                    bottom = std::max(y,bottom);
                }
                if (y > height*.18 && y < height*.63 && pixel[1] > 175 && pixel[2] < 170) ++lime;
            }
        }
        if (time == 2.) {
            const int columns = right-left+1, rows = bottom-top+1;
            require(columns > 0 && rows > 0 && columns*9 == rows*61,
                    "Clipped or stretched name in the 61 by 9 title grid");
        }
        if (time == 5.6) require(lime > height/6,"Missing Vortex mark");
        return hash;
    };
    require(!frame(0.) && !frame(film.duration),"Missing fade to black");
    const auto author = frame(2.);
    const auto logo = frame(5.6);
    require(author != logo && frame(1.) != author && frame(3.7) != frame(4.3),"Static title sequence");
    require(frame(2.) == author && frame(5.6) == logo,"Frame depends on playback history");
}

void controls(woe::RscArchive& archive) {
    auto screen = display(320,240,"software");
    auto* renderer = screen.renderer();
    vortex::input::SDLInput input(screen.window(),{SDL_SCANCODE_SPACE},SDL_BUTTON_LEFT);
    const auto send = [&](SDL_EventType type) {
        SDL_Event event{};
        event.type = type;
        if (type == SDL_EVENT_KEY_DOWN) {
            event.key.scancode = SDL_SCANCODE_SPACE;
            event.key.windowID = input.windowId();
        } else if (type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            event.button.windowID = input.windowId();
            event.button.button = SDL_BUTTON_LEFT;
        } else if (type != SDL_EVENT_QUIT) event.window.windowID = input.windowId();
        require(SDL_PushEvent(&event),SDL_GetError());
    };
    for (auto action : {SDL_EVENT_KEY_DOWN,SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_EVENT_QUIT}) {
        require(vortex::presentation::logicalCanvas(renderer,100,100),SDL_GetError());
        send(SDL_EVENT_WINDOW_FOCUS_LOST);
        send(SDL_EVENT_KEY_DOWN);
        send(SDL_EVENT_WINDOW_FOCUS_GAINED);
        send(action);
        send(SDL_EVENT_QUIT); // Bound the loop if the skip regresses.
        require(woe::author_intro(renderer,input,archive,320,240) == (action != SDL_EVENT_QUIT),"Skip/quit");
        SDL_FlushEvents(SDL_EVENT_FIRST,SDL_EVENT_LAST);
        int width = 0, height = 0;
        SDL_RendererLogicalPresentation mode{};
        require(SDL_GetRenderLogicalPresentation(renderer,&width,&height,&mode) &&
                width == 100 && height == 100,"Leaked renderer state");
    }
}
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    try {
        require(SDL_Init(SDL_INIT_VIDEO),SDL_GetError());
        woe::RscArchive archive(std::filesystem::path(argv[1])/"WOE.RSC");
        const auto* driver = argc >= 4 ? argv[3] : "software";
        const std::filesystem::path out = argc >= 3 ? argv[2] : "";
        if (!out.empty()) std::filesystem::create_directories(out);
        frames(archive,320,240,out,driver);
        frames(archive,960,540,out,driver);
        frames(archive,1344,576,out,driver);
        controls(archive);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        SDL_Quit();
        return 1;
    }
    SDL_Quit();
}
