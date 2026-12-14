#pragma once

#include <vortex/platform/sdl_presentation.h>

#include <string_view>

namespace vortex::input { class SDLInput; }

namespace woe {
class RscArchive;

// Renderer-local artwork. Absolute seconds permit deterministic capture without
// touching the application clock, input queue, game random stream or audio.
class AuthorIntro {
public:
    static constexpr double duration = 7.4;
    AuthorIntro(SDL_Renderer*, RscArchive&, int width, int height);
    bool draw(double seconds) const;
private:
    SDL_Renderer* renderer_;
    int width_, height_;
    vortex::presentation::GlyphTextures letters_;
    vortex::presentation::FrameTexture sky_, flare_, logo_;

    bool light(float x, float y, float width, float height, SDL_Color color) const;
    bool title(std::string_view text, float centerY, float size, float opacity,
               float reveal = 1.f) const;
    bool orbit(float time, float progress) const;
    bool dawn(float time) const;
};

// Startup only. False indicates an application quit, true includes user skip.
bool author_intro(SDL_Renderer*, vortex::input::SDLInput&, RscArchive&, int width, int height);
}
