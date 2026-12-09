#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// FNV-1a on bytes in a defined order, independent of host integer layout.
struct Digest {
    std::uint64_t value = 14695981039346656037ull;
    void byte(unsigned v) { value = (value ^ (v & 255)) * 1099511628211ull; }
    void word(unsigned v) { byte(v); byte(v >> 8); }
    template<class Bytes> void bytes(const Bytes& data) { for (auto v : data) byte(v); }
};

void check_resources(const woe::HudResources& hud) {
    const auto& frame = hud.bank.pieces.at(hud.frame_piece);
    check(frame.width == 296 && frame.height == 176 && frame.indices.size() == 16888, "Frame extent");
    for (const auto& run : frame.runs) {
        for (unsigned j = 0; j < run.length; ++j) {
            const auto screen = (run.y+j+hud.frame_y)*320 + run.x+hud.frame_x;
            check(frame.indices.at(run.first_index+j) == hud.helmet.indices.at(screen), "H4 frame placement");
        }
    }
    check(std::count(hud.visor_open.begin(), hud.visor_open.end(), 1) == 35208, "H4 visor opening");
    check(std::none_of(hud.visor_open.begin(), hud.visor_open.begin()+3*256,
                       [](auto pixel) { return pixel != 0; }), "Upper visor edge");

    // Reference bytes from the DOS GS banks at 397B6h, 393B6h and 667CEh.
    Digest sprites, runs, indices;
    for (const auto& sprite : hud.bank.sprites) sprites.bytes(sprite);
    for (const auto& piece : hud.bank.pieces) {
        for (const auto& run : piece.runs) {
            runs.word(run.x); runs.word(run.y); runs.word(run.length);
        }
        indices.bytes(piece.indices);
    }
    check(hud.bank.sprites.size() == 202 && sprites.value == 0x73bfaf6edcfda2fcull, "999 sprite streams");
    check(runs.value == 0x3eeb3efdfeafc937ull && indices.value == 0xbb3ce44868612511ull, "999 masked pieces");

    Digest helmet, colors, glyphs, widths, compass, cursors, regions, portraits;
    helmet.bytes(hud.helmet.indices);
    for (const auto& color : hud.helmet.file_palette) colors.bytes(color);
    for (const auto& glyph : hud.glyphs) { glyphs.bytes(glyph.columns); widths.byte(glyph.width); }
    for (const auto& column : hud.compass) compass.bytes(column);
    for (const auto& cursor : hud.cursors) cursors.bytes(cursor);
    for (const auto& r : hud.cursor_regions) {
        regions.word(r.left); regions.word(r.top); regions.word(r.right); regions.word(r.bottom);
        regions.word(0xb282 + 256*r.cursor); regions.word(0);
    }
    for (const auto& bank : hud.portraits)
        for (const auto& frame_pixels : bank) portraits.bytes(frame_pixels);
    check(helmet.value == 0x971df4258ac7834bull && colors.value == 0x599deaa6ce5dce28ull, "Indexed PCX");
    check(glyphs.value == 0x8790c87ac437f5e5ull && widths.value == 0x441310da7c786891ull, "DOS glyphs");
    check(compass.value == 0xed48572c07f04530ull && cursors.value == 0x8070af161cd2f33bull, "DOS instruments");
    check(regions.value == 0x9c63d9caf376ebfcull, "Cursor coordinates and pointer order");
    check(portraits.value == 0xb87a181b7951aaa2ull, "Portrait banks and column order");
}

void check_captures(const woe::HudResources& hud, const woe::HudScreen& h0, const char* sample_file) {
    std::ifstream input(sample_file, std::ios::binary);
    std::array<std::uint8_t, 320*240> screen;
    const auto read = [&] {
        check(bool(input.read(reinterpret_cast<char*>(screen.data()), screen.size())), "Incomplete DOS capture");
    };
    read();
    int h0_matches = 0;
    for (std::size_t n = 0; n < screen.size(); ++n)
        if (screen[n] == h0.indices[n]) ++h0_matches;
    check(h0_matches == 74097, "H0 screen in DOS capture 008");
    // C19Ch selected F5 frames 0 (top) and 1 (lower 21 rows) in capture 008.
    for (int y = 0; y < hud.portrait_size; ++y)
        for (int x = 0; x < hud.portrait_size; ++x)
            check(screen[(hud.portrait_y+y)*320+hud.portrait_x+x] == hud.portraits[5][y < 27 ? 0 : 1][48*y+x],
                  "DOS F5 portrait pixel");
    for (int expected : {39323, 36902}) {
        read();
        if (expected == 39323) {
            // At the entry pose the heading selects column 119, with a 23-column lead.
            for (int i = 0; i < hud.compass_columns; ++i) {
                const auto& column = hud.compass[(119-23+i) % 128];
                for (int j = 0; j < 12; ++j)
                    if (column[j]) check(screen[(hud.compass_bottom-j)*320+hud.compass_right-i] == column[j],
                                         "DOS compass column");
            }
        }
        int matches = 0;
        for (std::size_t n = 0; n < screen.size(); ++n)
            if (hud.helmet.indices[n] != 255 && hud.helmet.indices[n] == screen[n]) ++matches;
        check(matches == expected, "Static H4 indices in DOS gameplay");
    }
    unsigned x = 28;
    for (const char c : std::string("MINE ENTRANCE LOCKED")) {
        if (c == ' ') { x += 4; continue; }
        const auto& glyph = hud.glyphs[c-'A'];
        for (unsigned i = 0; i < 5*glyph.width; ++i) {
            const auto ink = glyph.columns[i];
            if (ink) check(screen[(2+i%5)*320+x+i/5] == std::uint8_t(ink+0x31), "DOS message glyph");
        }
        x += glyph.width+1;
    }
}
}

int main(int argc, char** argv) try {
    if (argc == 3 && std::string(argv[1]) == "--bank") {
        woe::RscArchive archive(argv[2]);
        const auto bank = woe::HudBank::load(archive);
        for (const auto i : {0, 30}) {
            const auto& piece = bank.pieces[i];
            check(piece.runs.size() == 2 && piece.runs[1].first_index == 1 &&
                  piece.runs[1].x == 4 && piece.runs[1].y == 1, "Synthetic sparse coordinates");
            check(piece.indices.size() == 2 && piece.indices[0] == 0 &&
                  piece.indices[1] == (i == 0 ? 10 : 255), "Synthetic opaque zero or pixel packing");
        }
        return 0;
    }
    if (argc != 2 && argc != 3) return 2;
    const std::filesystem::path root(argv[1]);
    woe::RscArchive archive(root / "WOE.RSC");
    const auto hud = woe::HudResources::load(archive, root / "WOE.EXE");
    check_resources(hud);
    if (argc == 3) check_captures(hud, woe::HudScreen::load(archive, "H0.PCX"), argv[2]);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
