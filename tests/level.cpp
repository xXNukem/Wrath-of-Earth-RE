#include "test_check.h"
#include "level_fixture.h"
#include "resources/dos_data.h"
#include "resources/level_stream.h"
#include "world/level.h"
#include "resources/texture_library.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

namespace {
using namespace level_fixture;

void check(bool condition) {
    if (!condition) throw std::runtime_error("Unexpected synthetic level result");
}

using woe_test::expect_rejection;

void decoder_test() {
    constexpr std::array<std::uint8_t, 5> record{0, 0x23, 0x81, 0x45, 0xff};
    static_assert(woe::dos_data::word(record, 1) == 0x8123);
    static_assert(woe::dos_data::dword(record, 1) == 0xff458123);
    for (int v = 0; v <= 255; ++v)
        check(woe::dos_data::signed_byte(static_cast<std::uint8_t>(v)) == (v < 128 ? v : v - 256));
    const Bytes bytes(record.begin(), record.end());
    expect_rejection<std::out_of_range>([&] { woe::dos_data::word(bytes, 4); }, "Read a partial word");
    expect_rejection<std::out_of_range>(
        [&] { woe::dos_data::dword(bytes, 2); }, "Read a partial double word");
    expect_rejection<std::out_of_range>(
        [&] { woe::dos_data::word(bytes, std::numeric_limits<std::size_t>::max()); }, "Word offset wrapped");

    Codes codes;
    codes.put('A');
    codes.put(259); // previous + first(previous)
    codes.put(257);
    codes.put(259, 10);
    codes.put(258, 10);
    codes.put('B');
    codes.put(256);
    check(woe::decode_level_stream(codes.bytes, 6) == Bytes({'A','A','A','A','A','B'}));
    // Skip the same grow and reset codes without expanding the dictionary.
    Codes last;
    last.put('C');
    last.put(256);
    Bytes joined{0xff};
    joined.insert(joined.end(), codes.bytes.begin(), codes.bytes.end());
    joined.insert(joined.end(), {0, 0xff});
    joined.insert(joined.end(), last.bytes.begin(), last.bytes.end());
    check(woe::read_following_stream(joined, 0, 2, 1) == Bytes{'C'});
    expect_rejection<std::runtime_error>(
        [&] { woe::decode_level_stream(codes.bytes, 5); }, "Exceeded level output limit");
    codes.bytes.pop_back();
    expect_rejection<std::runtime_error>(
        [&] { woe::decode_level_stream(codes.bytes, 6); }, "Accepted a truncated final code");
    expect_rejection<std::runtime_error>(
        [] { woe::read_panorama_stream({0,0x42}, 0); }, "Skipped a missing panorama marker");
    expect_rejection<std::runtime_error>(
        [] { woe::read_panorama_stream({0xff,0}, 0); }, "Accepted a truncated panorama stream");
    Codes invalid;
    invalid.put(259);
    expect_rejection<std::runtime_error>(
        [&] { woe::decode_level_stream(invalid.bytes, 10); }, "Allowed a reference before the first literal");
    Codes wide;
    for (unsigned width = 9; width <= 32; ++width) wide.put(257, width);
    expect_rejection<std::runtime_error>(
        [&] { woe::decode_level_stream(wide.bytes, 10); }, "Decoded a code wider than 32 bits");
    wide.bytes.insert(wide.bytes.begin(), 0xff);
    expect_rejection<std::runtime_error>(
        [&] { woe::read_following_stream(wide.bytes, 0, 2, 10); }, "Skipped a code wider than 32 bits");
}

void script_branches(const Bytes& decoded) {
    // CASE selects branch 7. A text lookup inside it must resume at LINE,
    // then return to the outer block and skip the right operand of OR.
    Bytes code(0x18);
    auto point_here = [&](std::size_t offset) {
        code.at(offset) = static_cast<std::uint8_t>(code.size());
        code.at(offset + 1) = static_cast<std::uint8_t>(code.size() >> 8);
    };
    point_here(0x10); // enterCell
    code.insert(code.end(), {1, 0, 0});
    const auto table = code.size();
    code.resize(table + 512, 0xff);
    code.insert(code.end(), {0, 7});
    point_here(table + 2 * 7);
    code.insert(code.end(), {0x26, 0, 0, 0x25, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 4});
    point_here(table - 2);
    code.insert(code.end(), {7, 0, 4, 3, 0, 0});
    const auto continuation = code.size();
    code.insert(code.end(), {0, 0, 0, 5, 0xfe});
    point_here(continuation);
    code.insert(code.end(), {0x23, 4});
    point_here(0x16); // Text directory
    code.insert(code.end(), {0, 0});
    point_here(code.size() - 2);
    code.insert(code.end(), {0x34, 2, 0, 44, 0xfd, 0xff});

    auto session = std::make_shared<woe::ScenarioState>();
    auto level = load_fixture(decoded, 8192, scenario_tail(code), "im003-synthetic.rsc", 0, session);
    check(level.update_cell({}));
    const auto commands = level.take_hud_commands();
    check(session->variables[4] == 5 && commands.size() == 3);
    check(commands[0].op == woe::HudOpcode::text && commands[0].duration == 0x234 &&
          commands[0].glyphs == Bytes{0, 44, 0xfd});
    check(commands[1].op == woe::HudOpcode::line && commands[1].args == std::array<unsigned, 5>{1,2,3,4,5});
    check(commands[2].op == woe::HudOpcode::redraw);
}

void event_retry(const Bytes& decoded) {
    // An event that fails before its return must be attempted again, even if
    // the player has not left the cell in the meantime.
    Bytes script(0x18);
    script[0x10] = 0x18;
    script.insert(script.end(), {0x28, 0xff});
    auto session = std::make_shared<woe::ScenarioState>();
    auto load = [&] {
        return load_fixture(decoded, 8192, scenario_tail(script), "im003-synthetic.rsc", 0, session);
    };
    auto level = load();
    for (int attempt = 0; attempt < 2; ++attempt) {
        expect_rejection<std::runtime_error>([&] { level.update_cell({}); }, "Accepted a failed cell event");
        check(!session->showCountdown && level.take_hud_commands().empty());
    }

    script[0x12] = 0x18;
    auto invalid = load();
    session->showCountdown = 1;
    session->variables[512] = 9;
    for (int attempt = 0; attempt < 2; ++attempt) {
        expect_rejection<std::runtime_error>(
            [&] { invalid.initialize_script({}); }, "Accepted a failed entry script");
        check(session->showCountdown == 1 && session->variables[512] == 9);
    }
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
        expect_rejection<std::runtime_error>(
            [&] { level.update_interaction(4,true,{}); }, "Accepted a partial interaction");
        check(!level.take_reposition() && !level.requested_level() && level.attribute(12,7,3) == appearance);
        for (unsigned i = 0; i < before.size(); ++i) {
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
    expect_rejection<std::runtime_error>([&] { woe::require_texture(slots, 0); }, "Read a missing texture");
    expect_rejection<std::runtime_error>(
        [&] { woe::require_texture(slots, 2); }, "Read a slot past the bank");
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
    script_branches(decoded);
    event_retry(decoded);
    script_rollback(decoded);
    auto level = load_fixture(decoded, 8192);
    expect_rejection<std::out_of_range>([] {
        woe::RscArchive archive("im003-synthetic.rsc");
        woe::Level::load(archive,12,8192);
    }, "Loaded level 12");
    check(level.decoded() == decoded && level.resource().back() == 0xcc);
    check(!level.occupied(0, 0));
    for (int signX : {-1, 1}) for (int signY : {-1, 1}) {
        const int x = 0xff00 + signX * 0x6800, y = 0xff00 + signY * 0x6800;
        check(level.occupied(x, y));
        check(!level.occupied(x + signX, y));
        check(!level.occupied(x, y + signY));
    }
    // An off-grid device has no cell from which to read an occupant.
    auto& ground = level.ground_objects();
    ground.push_back({{0x1b, 255, 255}, 1});
    level.sample_animations({});
    check(ground.back().id() == 0x1b);
    check(level.attribute(127, 127, 9) == 27);
    check(level.library_offset(0) == 4096 && !level.library_offset(255));
    expect_rejection<std::out_of_range>([&] { level.attribute(128, 0, 0); }, "Accepted column 128");
    expect_rejection<std::out_of_range>([&] { level.attribute(0, 128, 0); }, "Accepted row 128");
    expect_rejection<std::out_of_range>([&] { level.attribute(0, 0, 10); }, "Accepted plane 10");
    expect_rejection<std::out_of_range>([&] { level.library_offset(256); }, "Accepted library slot 256");
    expect_rejection<std::runtime_error>(
        [&] { load_fixture(decoded, 8191); }, "Loaded a partial library block");
    decoded[0x29800] = 1;
    expect_rejection<std::runtime_error>(
        [&] { load_fixture(decoded, 16384); }, "Loaded an unaligned library block");
    expect_rejection<std::runtime_error>([] { load_fixture({}, 0); }, "Loaded an empty level");
    std::filesystem::remove("im003-synthetic.rsc");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
