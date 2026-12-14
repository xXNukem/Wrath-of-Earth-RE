#include "test_check.h"

#include "resources/music.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using woe::Music;
using woe_test::require;
using Write = std::pair<unsigned, unsigned>;

void malformed(woe::RscArchive& archive) {
    const auto original = archive.read("SND.BIN");
    const auto reject = [](const auto& data) {
        woe_test::expect_rejection<std::exception>([&] {
            Music invalid(data, {}, [](auto, auto) {});
        }, "Invalid SND.BIN accepted");
    };
    auto data = original;
    data.pop_back();
    reject(data);
    for (const auto& change : std::array<Write,6>{{
            {0x1235,0}, {0x1237,0xff}, {0x1509,0xff}, {0x23fe,0x90}, {0x1a3,0xff}, {0x240b,0x70}}}) {
        data = original;
        data.at(change.first) = Music::Byte(change.second);
        reject(data);
    }
    data = original;
    data[0x23fe] = 0x88;
    data[0x23ff] = 8;
    data[0x2400] = 0x15;
    reject(data);
}

void controls(woe::RscArchive& archive, const std::filesystem::path& exe) {
    std::vector<Write> events;
    events.reserve(256);
    auto sequence = Music::load(archive, exe, [&](auto reg, auto value) { events.emplace_back(reg, value); });
    sequence.start();
    require(events.size() == 25 && sequence.selector() == 0, "Startup");
    events.clear();
    for (unsigned i = 0; i < 255; ++i) sequence.interrupt();
    require(events.empty(), "Early interrupt");
    sequence.interrupt();
    require(!events.empty(), "Missing first carry");
    constexpr std::array<unsigned,12> ids{4,2,3,4,5,4,2,3,5,3,5,2};
    for (unsigned i = 0; i < ids.size(); ++i) {
        events.clear();
        sequence.enter_level(i);
        require(sequence.selector() == ids[i] && events.size() == 23, "Level transition");
        require(events[0].first == 0x43 && (events[0].second & 63) == 63 && events[7].first == 0xb0 &&
                events[16] == Write{0x43,1}, "Mute, release, restore");
        sequence.enter_level(i);
        require(events.size() == 23, "Restart on same level");
    }
    sequence.enter_level(1);
    sequence.interrupt();
    sequence.enter_level(6);
    events.clear();
    for (int i = 0; i < 3; ++i) sequence.interrupt();
    require(events.empty(), "Changed IRQ phase");
    sequence.interrupt();
    require(!events.empty(), "Shared score did not restart");
    sequence.return_to_title();
    require(sequence.selector() == 0, "Exit");
    woe_test::expect_rejection<std::invalid_argument>([&]{sequence.start(6);}, "Bad selector");

    sequence.start(4);
    for (int i = 0; i < 282; ++i) sequence.interrupt();
    events.clear();
    sequence.cycle_volume();
    require(sequence.volume() == 0 && events.size() == 9, "Disable");
    for (int i = 0; i < 10000; ++i) sequence.interrupt();
    require(events.size() == 9, "Writes during pause");
    events.clear();
    for (int i = 0; i < 10; ++i) sequence.cycle_volume();
    require(sequence.volume() == 250 && events.size() == 70, "Volume cycle");
    for (const auto& event : events) require(event.first < 0x60, "Resume retriggered note");
    events.clear();
    for (int i = 0; i < 500; ++i) sequence.interrupt();
    const auto resumed = events;
    sequence.start(4);
    for (int i = 0; i < 282; ++i) sequence.interrupt();
    events.clear();
    for (int i = 0; i < 500; ++i) sequence.interrupt();
    require(!events.empty() && events == resumed, "Resume lost cursor or phase");
}
}

int main(int argc, char** argv) try {
    if (argc != 3) return 2;
    const std::filesystem::path root(argv[1]);
    const auto exe = root / "WOE.EXE";
    woe::RscArchive archive(root / "WOE.RSC");
    malformed(archive);
    controls(archive, exe);

    constexpr std::array<unsigned,6> calls{150000,25000,20000,25000,20000,20000};
    for (unsigned id = 0; id < calls.size(); ++id) {
        std::ofstream out(std::filesystem::path(argv[2]) / ("T" + std::to_string(id) + ".RAW"),
                          std::ios::binary);
        std::uint32_t irq = 0;
        bool on_time = true;
        auto music = Music::load(archive, exe, [&](auto reg, auto value) {
            if (irq && (irq < 256 || (irq - 256) % 5)) on_time = false;
            const auto tick = irq ? (irq - 256) / 5 : 0xffffffffu;
            for (unsigned i = 0; i < 32; i += 8) out.put(char(tick >> i));
            out.put(char(reg));
            out.put(char(value));
        });
        music.start(id);
        const auto last_irq = 256 + 5 * (calls[id] - 1);
        for (irq = 1; irq <= last_irq; ++irq) music.interrupt();
        require(on_time, "Write outside a music interrupt");
        out.close();
        require(bool(out), "Cannot write test stream");
    }
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
