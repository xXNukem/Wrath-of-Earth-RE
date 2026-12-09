#include "resources/level_stream.h"
#include "level_fixture.h"
#include "world/level.h"
#include "resources/texture_library.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace level_fixture;

void check(bool condition) {
    if (!condition) throw std::runtime_error("Unexpected synthetic level result");
}

template<class Error, class F>
void rejects(F function) {
    try {
        function();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Expected level error");
}

void decoder_test() {
    Codes codes;
    codes.put('A');
    codes.put(259); // previous + first(previous)
    codes.put(257);
    codes.put(259, 10);
    codes.put(258, 10);
    codes.put('B');
    codes.put(256);
    check(woe::decode_level_stream(codes.bytes, 6) == Bytes({'A','A','A','A','A','B'}));
    rejects<std::runtime_error>([&] { woe::decode_level_stream(codes.bytes, 5); });
    codes.bytes.pop_back();
    rejects<std::runtime_error>([&] { woe::decode_level_stream(codes.bytes, 6); });
    rejects<std::runtime_error>([] { woe::read_panorama_stream({0,0x42}, 0); });
    rejects<std::runtime_error>([] { woe::read_panorama_stream({0xff,0}, 0); });
    Codes invalid;
    invalid.put(259);
    rejects<std::runtime_error>([&] { woe::decode_level_stream(invalid.bytes, 10); });
    Codes wide;
    for (unsigned width = 9; width <= 32; ++width) wide.put(257, width);
    rejects<std::runtime_error>([&] { woe::decode_level_stream(wide.bytes, 10); });
}

void script_rollback(Bytes decoded) {
    // Two linked field panels at (12,7) and (13,7).
    constexpr unsigned directory = 0x29c00;
    std::fill_n(decoded.begin()+directory,24,0);
    decoded[directory+4] = 2;
    for (unsigned offset : {6,12,18}) decoded[directory+offset] = 18;
    const Bytes panels{12,7,0,0x88,0x64,0,1,0xff,0, 13,7,0,0x88,0x64,0,0xff,0,0};
    std::copy(panels.begin(),panels.end(),decoded.begin()+directory+24);

    Bytes script(0x18);
    script[6] = 0x18;
    // IF variable 3 == 0, write it, A3, lock/A9 and texture. Signal use and exit,
    // then reject the event. A leaked variable would bypass this branch on retry.
    script.insert(script.end(), {0,0xff,0xff,0,0, 1,0x0e,0,3,0,0,
                                 7,0,3,0,1, 3,0,12,0,7,0,19, 6,0,0,0,0,
                                 8,0,1,0,42, 2,0,33,0,123,0,0, 5,9,0,77, 0xff});
    script[0x1b] = static_cast<std::uint8_t>(script.size());
    script.push_back(4);

    const auto tail=scenario_tail(script);
    auto level = load_fixture(decoded, 8192, tail);
    const auto appearance = level.attribute(12,7,3);
    const auto before = level.panels();
    for (int attempt = 0; attempt < 2; ++attempt) {
        rejects<std::runtime_error>([&] { level.update_interaction(4,true,{}); });
        check(!level.take_reposition() && !level.requested_level() && level.attribute(12,7,3) == appearance);
        for (std::size_t i = 0; i < before.size(); ++i) {
            check(level.panels()[i].raw == before[i].raw);
            check(level.attribute(12+i,7,9) == level.LevelData::attribute(12+i,7,9));
        }
    }
}


}

int main() try {
    decoder_test();
    woe::TextureSlots slots(2);
    slots[1].emplace();
    check(&woe::require_texture(slots, 1) == &slots[1].value());
    rejects<std::runtime_error>([&] { woe::require_texture(slots, 0); });
    rejects<std::runtime_error>([&] { woe::require_texture(slots, 2); });
    Bytes decoded(0x29c00, 0xff); // The instance directory starts at 29C00h.
    decoded[0x27fff] = 27;
    decoded.resize(0x31422, 0);
    // Three records in cell (0,0). The second replaces the first and the
    // third is inactive. The surviving centre lies next to cell (1,1).
    decoded[0x29c0a] = 3;
    decoded[0x29c0c] = decoded[0x29c12] = 3 * 34;
    const auto second = 0x29c18 + 34;
    decoded[second + 1] = decoded[second + 5] = 0xff;
    decoded[second + 15] = 0xfb;
    decoded[second + 34 + 15] = 4;
    std::fill_n(decoded.begin() + 0x29800, 4, 0);
    decoded[0x29801] = 0x10;
    script_rollback(decoded);
    auto level = load_fixture(decoded, 8192);
    woe::RscArchive archive("im003-synthetic.rsc");
    rejects<std::out_of_range>([&] { woe::Level::load(archive,12,8192); });
    check(level.decoded() == decoded && level.resource().back() == 0xcc);
    check(!level.occupied(0, 0));
    for (int signX : {-1, 1}) for (int signY : {-1, 1}) {
        const int x = 0xff00 + signX * 0x6800, y = 0xff00 + signY * 0x6800;
        check(level.occupied(x, y));
        check(!level.occupied(x + signX, y));
        check(!level.occupied(x, y + signY));
    }
    check(level.attribute(127, 127, 9) == 27);
    check(level.library_offset(0) == 4096 && !level.library_offset(255));
    rejects<std::out_of_range>([&] { level.attribute(128, 0, 0); });
    rejects<std::out_of_range>([&] { level.attribute(0, 128, 0); });
    rejects<std::out_of_range>([&] { level.attribute(0, 0, 10); });
    rejects<std::out_of_range>([&] { level.library_offset(256); });
    rejects<std::runtime_error>([&] { load_fixture(decoded, 8191); });
    decoded[0x29800] = 1;
    rejects<std::runtime_error>([&] { load_fixture(decoded, 16384); });
    rejects<std::runtime_error>([] { load_fixture({}, 0); });
    std::filesystem::remove("im003-synthetic.rsc");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
