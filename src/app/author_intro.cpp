#include "app/author_intro.h"

#include <SDL3/SDL.h>
#include <vortex/core/graphics/color.h>
#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/math/constants.h>
#include <vortex/core/timeline.h>
#include <vortex/input/sdl_input.h>
#include <vortex/platform/sdl_presentation.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string_view>

namespace woe {
namespace {
using vortex::opacity;
using vortex::smoothStep;

constexpr float hub = .389f;
constexpr float tau = float(2*vortex::math::pi);
struct Letter : vortex::GlyphMetrics {
    std::size_t index;
};
}

bool AuthorIntro::light(float x, float y, float width, float height, SDL_Color color) const {
    // All positions use the same frame-height unit in both directions.
    const SDL_FRect out{width_*.5f+(x-.5f*width)*height_,(y-.5f*height)*height_,
                        width*height_,height*height_};
    return !color.a || (SDL_SetTextureColorMod(flare_.get(),color.r,color.g,color.b) &&
                        SDL_SetTextureAlphaMod(flare_.get(),color.a) &&
                        SDL_RenderTexture(renderer_,flare_.get(),nullptr,&out));
}

bool AuthorIntro::title(std::string_view text, float centerY, float size, float strength,
                        float reveal) const {
    if (strength <= 0) return true;
    const auto run = vortex::GlyphRun{text,[&](std::string_view s, std::size_t i) {
        const auto c = s[i];
        if (c == ' ') return Letter{{5,1,vortex::GlyphKind::gap},0};
        const auto index = std::size_t(c >= 'a' ? c-'a'+26 : c-'A');
        return Letter{{letters_.width(index)+1},index};
    }};
    const int span = run.width()-1;
    const auto unit = std::max(1.f,std::round(std::min(height_*size/9,width_*.92f/span)));
    const float left = std::round((width_-unit*span)*.5f);
    const float top = std::round(height_*centerY-unit*4.5f);
    const float sweep = (reveal*1.35f-.15f)*span*unit;
    const bool ok = run.visit(left,top,unit,0,[&](const Letter& glyph,float x,float y) {
        const auto lit = smoothStep(sweep-(x-left),8*unit)*strength;
        if (lit == 0) return true;
        const auto shadow = SDL_Color{9,67,157,opacity(lit)};
        const auto face = SDL_Color{255,255,255,opacity(lit)};
        return (unit < 2 || letters_.draw(renderer_,glyph.index,x,y+std::round(unit*.6f),unit,shadow)) &&
               letters_.draw(renderer_,glyph.index,x,y,unit,face);
    });
    if (!ok || reveal >= 1) return ok;
    const auto x = (left+sweep-width_*.5f)/height_;
    const auto pulse = std::sin(reveal*tau*.5f)*strength;
    return light(x,centerY,.24f,.38f,{93,225,255,opacity(pulse)}) &&
           light(x,centerY,.92f,.017f,{235,254,255,opacity(pulse)});
}

bool AuthorIntro::orbit(float time, float progress) const {
    // Spiral towards the mark at its blade spacing and hub radius.
    constexpr int blades = 16;
    const float entry = smoothStep(time-2.85f,.55)*(1-smoothStep(time-4.25f,.48));
    const float py = hub*height_;
    const float cx = .5f*width_;
    if (!SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_ADD)) return false;
    for (int i = 0; entry > 0 && i < blades; ++i) {
        const float phase = i*tau/blades;
        SDL_FPoint last{};
        for (int n = 0; n <= 38; ++n) {
            const float tail = n/38.f;
            const float travel = progress-.15f*tail;
            const float radius = .112f+(.71f+.04f*(i%3))*(1-travel);
            const float angle = phase+.35f+(travel-1)*5.17f;
            const float x = radius*std::cos(angle), y = radius*std::sin(angle);
            const SDL_FPoint point{cx+x*height_,py+y*height_};
            if (n == 0) {
                if (!light(x,hub+y,.063f,.063f,{171,255,226,opacity(entry)}) ||
                    !light(x,hub+y,.013f,.013f,{255,255,255,opacity(entry)})) return false;
            } else if (!SDL_SetRenderDrawColor(renderer_,128,255,224,opacity((1-tail)*entry)) ||
                       !SDL_RenderLine(renderer_,last.x,last.y,point.x,point.y)) return false;
            last = point;
        }
    }
    const float flash = smoothStep(time-4,.39)*(1-smoothStep(time-4.39f,.66));
    if (!light(0,hub,1.75f,.025f,{203,255,226,opacity(flash)}) ||
        !light(0,hub,.63f,.63f,{195,255,167,opacity(flash)})) return false;
    const float formed = smoothStep(time-4.02f,.62);
    if (!formed) return true;
    const float size = height_*(.30f+.23f*formed);
    const SDL_FRect box{cx-size*.5f,py-size*.5f,size,size};
    return light(0,hub,1.02f,1.02f,{23,104,72,opacity(formed,140)}) &&
           SDL_SetTextureAlphaMod(logo_.get(),opacity(formed)) &&
           SDL_RenderTextureRotated(renderer_,logo_.get(),nullptr,&box,45*(formed-1),nullptr,SDL_FLIP_NONE);
}

bool AuthorIntro::draw(double seconds) const {
    if (!std::isfinite(seconds)) return SDL_SetError("Invalid author intro time");
    const auto t = float(std::clamp(seconds,0.,duration));
    const auto signature = 1-smoothStep(t-2.79f,.58);
    if (!dawn(t)) return false;
    if (signature > 0) {
        const float lightUp = smoothStep(t-.45f,.68)*signature;
        if (!light(0,.448f,1.68f,.46f,{24,84,163,opacity(lightUp)}) ||
            !light(0,.561f,1.43f,.008f,{113,233,255,opacity(lightUp)}) ||
            !title("A Source Port by",.284f,.046f,signature*smoothStep(t-.24f,.6)) ||
            !title("xXNukem",.445f,.139f,signature,smoothStep(t-.49f,.95))) return false;
    }
    if (t >= 2.85f && (!orbit(t,smoothStep(t-2.85f,1.56)) ||
                       !title("Powered by",.091f,.039f,smoothStep(t-4.22f,.53)) ||
                       !title("Vortex Engine",.702f,.059f,1,smoothStep(t-4.19f,.81)))) return false;
    const float exposure = smoothStep(t,.62)*(1-smoothStep(t-6.57f,.83));
    return SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_BLEND) &&
           SDL_SetRenderDrawColor(renderer_,0,0,0,opacity(1-exposure)) &&
           SDL_RenderFillRect(renderer_,nullptr);
}

bool author_intro(SDL_Renderer* renderer, vortex::input::SDLInput& input, RscArchive& archive,
                  int width, int height) {
    using namespace vortex::presentation;
    using vortex::input::PumpStatus;
    RenderState state(renderer,BlendState::Preserve);
    if (!state.valid() || !logicalCanvas(renderer,width,height)) throw std::runtime_error(SDL_GetError());
    const AuthorIntro film(renderer,archive,width,height);
    input.releaseRelativeMouse();
    input.invalidateContext();
    const bool cursor = SDL_CursorVisible();
    SDL_HideCursor();
    double elapsed = 0;
    vortex::input::WindowClock clock(input.windowId(),input.focused(),SDL_GetTicksNS());
    vortex::input::ModalTiming timing;
    timing.delayMs = 4;
    const auto result = clock.play(timing,[&]{ return elapsed >= AuthorIntro::duration; },
        [&](const SDL_Event& event) {
            input.handleEvent(event,false);
            if (!clock.active()) return true;
            if (event.type == SDL_EVENT_KEY_DOWN && event.key.windowID == input.windowId()) return event.key.repeat;
            return event.type != SDL_EVENT_MOUSE_BUTTON_DOWN || event.button.windowID != input.windowId();
        },
        [&](double seconds){ elapsed += seconds; },
        [&]{ return presentFrame(renderer,[&]{ return film.draw(elapsed); }); },
        [](bool){});
    if (cursor) SDL_ShowCursor();
    if (result == PumpStatus::stopped) vortex::input::resetKeyboard(vortex::input::Discard::keysAndPointer);
    if (result == PumpStatus::failed || !state.restore()) throw std::runtime_error(SDL_GetError());
    return result != PumpStatus::quit;
}
}
