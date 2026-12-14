#include "app/author_intro.h"

#include "resources/rsc_archive.h"
#include "woe_vortex_logo.h"

#include <SDL3/SDL.h>
#include <vortex/core/graphics/color.h>
#include <vortex/core/graphics/indexed_material.h>
#include <vortex/core/math/random.h>
#include <vortex/core/timeline.h>
#include <vortex/platform/sdl_presentation.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
using vortex::presentation::FrameSurface;
using vortex::presentation::FrameTexture;

FrameTexture emblem(SDL_Renderer* renderer, int size) {
    auto* stream = SDL_IOFromConstMem(vortex_logo_png,sizeof vortex_logo_png);
    if (!stream) throw std::runtime_error(SDL_GetError());
    FrameSurface mark(SDL_LoadPNG_IO(stream,true));
    if (!mark) throw std::runtime_error(SDL_GetError());
    // Successive half reductions keep the fine turbine blades visible even
    // when the original 1024-square image occupies only a hundred pixels.
    while (mark->w >= 2*size && mark->w >= 2) {
        mark.reset(SDL_ScaleSurface(mark.get(),mark->w/2,mark->h/2,SDL_SCALEMODE_LINEAR));
        if (!mark) throw std::runtime_error(SDL_GetError());
    }
    FrameTexture texture(SDL_CreateTextureFromSurface(renderer,mark.get()));
    if (!texture || !SDL_SetTextureScaleMode(texture.get(),SDL_SCALEMODE_LINEAR) ||
        !SDL_SetTextureBlendMode(texture.get(),SDL_BLENDMODE_ADD))
        throw std::runtime_error(SDL_GetError());
    return texture;
}

// N_SETUP.DRV has capitals only. Recut the same stems and bowls at a six-row
// x-height for the mixed-case credits. Leave ascenders at the full cap height.
bool letter(const std::uint8_t* shape, int width, char c, int x, int y) {
    const auto ink = [&](int row) { return shape[9*x+row] >= 0x80; };
    if (c == 'S' && y == 0) return x >= 1;
    if (c < 'a') return ink(y);
    if (y < 3) {
        if (c == 'i') return ink(y);
        if (c == 't') return y && x >= 1 && x < 4;
        if (c == 'd') return x >= width-2;
        return (c == 'b' || c == 'k') && x < 2;
    }
    const int row = y-3;
    switch (c) {
    case 'b': return x < 2 || ink(row == 0 ? 0 : row == 5 ? 8 : 3);
    case 'd': return x >= width-2 || ink(row == 0 ? 0 : row == 5 ? 8 : 4);
    case 'e': return x < 2 || row == 0 || row == 3 || row == 5 || (row < 3 && x >= width-2);
    case 'g': return x >= width-2 || row == 0 || row == 5 || x < 2;
    case 'y': return x >= width-2 || row == 5 || x < 2;
    case 'i': return true;
    case 'k': return x < 2 || ink(row*8/5);
    case 'r': return x < 2 || (row == 0 && x < width-1) || (row == 1 && x >= width-2);
    case 't': return row == 0 || ink(3+row);
    case 'x': return ink(row < 3 ? row+1 : row+2);
    default: return ink((row*8+2)/5);
    }
}

void lettering(SDL_Renderer* renderer, RscArchive& archive, vortex::presentation::GlyphTextures& letters) {
    const auto setup = archive.read("N_SETUP.DRV",0,0x1971+26);
    if (setup.size() != 0x1971+26) throw std::runtime_error("Incomplete title font");
    // Cold chrome, with the original horizontal breaks preserved.
    constexpr std::array<std::uint32_t,9> paletteRows{
        0xffffffff,0xe3fbffff,0xc0f4ffff,0xa3edffff,0x81d8ffff,
        0x62baffff,0x91e5ffff,0xcdf9ffff,0xffffffff};
    std::array<std::uint32_t,256> palette{};
    std::copy(paletteRows.begin(),paletteRows.end(),palette.begin()+1);
    std::array<std::array<std::uint8_t,13*11>,52> glyphs{};
    std::array<vortex::IndexedMaterial,52> materials{};
    for (std::size_t i = 0; i < glyphs.size(); ++i) {
        const auto index = i%26;
        const int width = setup[0x1971+index];
        if (!width || width > 13) throw std::runtime_error("Invalid title font width");
        const auto c = char((i < 26 ? 'A' : 'a')+index);
        const auto* shape = setup.data()+0x555+117*index;
        auto& glyph = glyphs[i];
        for (int y = 0; y < 9; ++y)
            for (int x = 0; x < width; ++x)
                if (letter(shape,width,c,x,y)) glyph[width*y+x] = std::uint8_t(y+1);
        if (c == 'g' || c == 'y') {
            for (int x = width-2; x < width; ++x) glyph[9*width+x] = 8;
            for (int x = 1; x < width-1; ++x) glyph[10*width+x] = 9;
        }
        materials[i] = {glyph.data(),width,11,palette.data()};
    }
    if (!letters.load(renderer,materials.data(),materials.size())) throw std::runtime_error(SDL_GetError());
}

// Original artwork in units of one frame height, with overscan for the
// rising limb. Generate the plates once, never during playback.
constexpr int skyHeight = 600;
constexpr int skyWidth = 2160;
constexpr int skyRows = 690;

float dust(int x, int y) {
    const auto sample = vortex::math::hash32(std::uint32_t(x) ^ (std::uint32_t(y)<<16));
    return float(sample & 65535u)/65535.f;
}

float cloud(float x, float y) {
    const int u = int(x), v = int(y);
    const auto band = [&](int row) {
        return dust(u,row)*(1-(x-u))+dust(u+1,row)*(x-u);
    };
    return band(v)*(1-(y-v))+band(v+1)*(y-v);
}

std::uint32_t planet(int i, int j) {
    const float x = (i-.5f*skyWidth)/skyHeight;
    const float y = float(j)/skyHeight;
    const float depth = y-.86f-.194f*x*x;
    const float dawn = 1.f/(1+5*(x+.29f)*(x+.29f));
    const float grain = dust(i,j);
    const float latitude = 40*y+5*x*x;
    const float veil = .46f*cloud(i*.014f,latitude) + .29f*cloud(i*.053f,latitude*4) +
                       .19f*cloud(i*.093f,latitude*13) + .06f*grain;
    constexpr std::array<vortex::ColorStop,9> atmosphere{{
        {-.68f,{2,5,16}},{-.32f,{4,15,37}},{-.12f,{8,34,72}},{-.036f,{18,67,133}},
        {-.009f,{49,148,223}},{-.002f,{154,242,255}},{0,{232,255,255}},
        {.007f,{11,89,158}},{.055f,{1,7,23}}}};
    const auto color = vortex::sampleGradient(atmosphere,depth);
    float red = 0, green = 0, blue = 0;
    if (depth < 0) {
        const float star = grain > .9986f ? (grain-.9986f)*96000.f : 0;
        const float band = .035f+std::abs(y-.26f-.26f*x);
        const float nebula = veil*veil*2.f/band;
        red = star+nebula*.38f;
        green = star+nebula*.53f;
        blue = star+nebula;
    } else {
        const float cloudLight = std::max(0.f,veil-.43f)*87.f/(1+8*depth);
        const float cities = veil > .59f && grain > .92f ? 650.f*(veil-.59f) : 0;
        red = cloudLight*.52f+cities;
        green = cloudLight+cities*.68f;
        blue = cloudLight*1.6f+cities*.29f;
    }
    const float shade = .36f+.64f*dawn;
    const auto light = [shade](float base, float add) {
        return std::uint32_t(std::min(255.f,base*shade+add));
    };
    return vortex::packOpaqueRgb(light(color.r,red),light(color.g,green),light(color.b,blue));
}

FrameTexture plate(SDL_Renderer* renderer, int width, int height, std::uint32_t (*paint)(int,int)) {
    auto texture = vortex::presentation::createFrameTexture(renderer,width,height,SDL_PIXELFORMAT_RGBA8888,
        SDL_TEXTUREACCESS_STATIC,SDL_SCALEMODE_LINEAR,SDL_BLENDMODE_ADD);
    std::vector<std::uint32_t> pixels(std::size_t(width)*height);
    for (int j = 0; j < height; ++j)
        for (int i = 0; i < width; ++i) pixels[width*j+i] = paint(i,j);
    if (!texture || !SDL_UpdateTexture(texture.get(),nullptr,pixels.data(),4*width))
        throw std::runtime_error(SDL_GetError());
    return texture;
}

std::uint32_t starlight(int x, int y) {
    const float dx = (x-127.5f)/127.5f, dy = (y-127.5f)/127.5f;
    const float r = std::sqrt(dx*dx+dy*dy);
    const auto falloff = vortex::opacity((1-vortex::smoothStep(r,1))/(1+18*r*r));
    return vortex::packOpaqueRgb(falloff,falloff,falloff);
}
}

bool AuthorIntro::dawn(float time) const {
    using vortex::smoothStep;
    using vortex::opacity;
    const float rise = .105f*smoothStep(time,3.8)-.09f*smoothStep(time-3.1,2.4);
    const float limb = .876f-rise;
    const float firstLight = smoothStep(time,2.1);
    const float sun = 1.f-.8f*smoothStep(time-2.6,1.8);
    const auto scale = std::max(float(height_)/skyHeight,float(width_)/sky_->w);
    const SDL_FRect sky{(width_-sky_->w*scale)*.5f,-rise*height_,sky_->w*scale,sky_->h*scale};
    if (!SDL_RenderTexture(renderer_,sky_.get(),nullptr,&sky)) return false;
    // The local sun clears the limb as the author is revealed.
    const float y = limb-.012f*firstLight;
    const float exposure = (.25f+firstLight*.75f)*sun;
    return light(-.29f,y,1.52f,.89f,{44,130,244,opacity(exposure)}) &&
           light(-.29f,y,.64f,.39f,{255,138,76,opacity(exposure)}) &&
           light(-.29f,y,.24f,.19f,{255,215,164,opacity(exposure)}) &&
           light(-.29f,y,.068f,.068f,{255,255,255,opacity(sun)}) &&
           light(-.29f,y,2.55f,.019f,{255,216,155,opacity(exposure)}) &&
           light(-.29f,y,.023f,.57f,{182,211,255,opacity(exposure,115)});
}

AuthorIntro::AuthorIntro(SDL_Renderer* renderer, RscArchive& archive, int width, int height)
    : renderer_(renderer), width_(width), height_(height) {
    if (width <= 0 || height <= 0) throw std::invalid_argument("Invalid author intro dimensions");
    lettering(renderer,archive,letters_);
    // Match the projected logo footprint on the drawable. A 320x240
    // logical canvas can be displayed on a much denser Retina surface.
    SDL_FRect drawable{};
    if (!SDL_GetRenderLogicalPresentationRect(renderer,&drawable)) throw std::runtime_error(SDL_GetError());
    const auto pixels = drawable.h > 0 ? drawable.h : float(height);
    logo_ = emblem(renderer,int(std::clamp(pixels*.53f,1.f,1024.f)));
    sky_ = plate(renderer,skyWidth,skyRows,planet);
    flare_ = plate(renderer,256,256,starlight);
}
}
