#pragma once

#include "localization/catalog.h"
#include "resources/hud_resources.h"

#include <vortex/core/graphics/indexed_text.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace woe::localization {
// Keep the original N_SETUP advance. The strokes occupy the unused rows
// above the cap line. Inverted punctuation uses the original ink, rotated.
inline void decorate(vortex::BitmapGlyph& glyph, unsigned code, bool large) {
    if (code < acute) return;
    if (code >= question) {
        glyph.image.inverted = true;
        return;
    }
    using Point = vortex::GlyphPoint;
    static constexpr Point accent[]{{0,-1},{1,-2}};
    static constexpr Point tilde[]{{0,-1},{1,-2},{2,-1},{3,-2}};
    static constexpr Point dots[]{{0,-2},{2,-2}};
    static constexpr Point bigAccent[]{{0,-2},{1,-2},{1,-3},{2,-3}};
    static constexpr Point bigTilde[]{{0,-2},{1,-3},{2,-3},{3,-2},{4,-2},{5,-3}};
    static constexpr Point bigDots[]{{0,-2},{1,-2},{0,-3},{1,-3},{4,-2},{5,-2},{4,-3},{5,-3}};
    const int mid = glyph.image.width / 2;
    if (large) {
        if (code == enye) glyph.marks = {bigTilde,6,mid-3};
        else if (code == diaeresis) glyph.marks = {bigDots,8,mid-3};
        else glyph.marks = {bigAccent,4,mid-1};
    } else {
        if (code == enye) glyph.marks = {tilde,4};
        else if (code == diaeresis) glyph.marks = {dots,2};
        else glyph.marks = {accent,2,mid ? mid-1 : 0};
    }
}

inline auto hud_run(const HudResources& hud,std::string_view bytes) {
    return vortex::GlyphRun{bytes,[&hud](std::string_view input,std::size_t offset) {
        const auto code=std::uint8_t(input[offset]);
        using Glyph=vortex::BitmapGlyph;
        using Kind=vortex::GlyphKind;
        if (code==0xff) return Glyph{{0,1,Kind::end}};
        if (code==0xfe) return Glyph{{0,1,Kind::line}};
        if (code==0xfd) return Glyph{{4,1,Kind::gap}};
        if (code==0xfc) {
            static const auto block=[] {std::array<std::uint8_t,20> b{};b.fill(0xd1);return b;}();
            return Glyph{{5},{block.data(),4,5}};
        }
        const auto index = code >= acute && code <= exclamation
            ? base[code-acute] : unsigned(code);
        const auto& g=hud.glyphs.at(index);
        // DOS stores each column contiguously. Zero is keyed before tint.
        Glyph glyph{{int(g.width)+1},{g.width?g.columns.data():nullptr,int(g.width),5,5,0,0,false,true}};
        decorate(glyph,code,false);
        return glyph;
    }};
}

inline auto hud_run(const HudResources& hud,const Text& codes) {
    return hud_run(hud,std::string_view{codes.empty() ? "" : reinterpret_cast<const char*>(codes.data()),
                                        codes.size()});
}

// Borrows the verified 442Dh menu region and the label for the run's lifetime.
inline auto menu_run(const std::vector<std::uint8_t>& setup, std::string_view label) {
    return vortex::GlyphRun{label,[&setup](std::string_view s, std::size_t i) {
        using Glyph = vortex::BitmapGlyph;
        if (s[i] == ' ') return Glyph{{4,1,vortex::GlyphKind::gap}};
        if (s[i] == ':') {
            static constexpr std::uint8_t dots[]{
                47,129,130,47,47,47,135,136,47,47,129,130,47,47,47,135,136,47};
            return Glyph{{4},{dots,2,9,9,0,0,false,true}};
        }
        std::size_t bytes;
        const unsigned value = letter(s.substr(i),bytes);
        const auto code = value <= exclamation ? value : 36;
        const auto index = code < acute ? code : base[code-acute];
        const int width = setup.at(0x1971+index);
        Glyph glyph{{width+1,bytes},{setup.data()+0x555+117*index,width,9,9,0,0,false,true}};
        decorate(glyph,code,true);
        return glyph;
    }};
}
}
