#include "app/save_slot.h"
#include "test_check.h"

#include <SDL3/SDL_scancode.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {
namespace fs = std::filesystem;
using woe_test::expect_rejection;
using woe_test::require;
using woe::SaveSlot;
using woe::SessionEvent;
using woe::slot_label;
using Kind = SessionEvent::Kind;
using Bytes = std::vector<std::uint8_t>;

struct Scratch {
    fs::path directory = fs::temp_directory_path() /
        ("woe-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Scratch() { require(fs::create_directory(directory), "Test directory"); }
    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(directory, ignored);
    }
};

Bytes read_bytes(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void check_layout(const fs::path& path) {
    require(slot_label(path) == "EMPTY", "Missing slot label");
    const SaveSlot slot{"A", 1, 0, false, {{Kind::reset}}};
    slot.write(path);
    const Bytes fixture{
        'W', 'O', 'E', 'J', 1, 1, 0, 0, 1, 0, 0, 0, 'A', 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x26, 0x85, 0x81, 0xf8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xd6, 0xd5, 0x64, 0x58
    };
    require(read_bytes(path) == fixture && slot_label(path) == "A", "Unexpected v1 representation");

    const auto reject = [&](const Bytes& bytes) {
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        file.close();
        require(bool(file), "Malformed fixture write");
        expect_rejection<std::runtime_error>([&] { SaveSlot::read(path); }, "Bad slot accepted");
    };
    for (std::size_t n = 0; n < fixture.size(); ++n) {
        reject(Bytes(fixture.begin(), fixture.begin() + std::ptrdiff_t(n)));
        require(slot_label(path) == "DAMAGED", "Truncated preview");
        auto damaged = fixture;
        damaged[n] ^= 0x80;
        reject(damaged);
    }
    auto extra = fixture;
    extra.push_back(1);
    reject(extra);
}

void round_trip(const fs::path& path) {
    constexpr std::uint64_t time = 4900000000;
    SaveSlot slot{"MISSION 1", 3, 0, true, {
        {Kind::reset}, {Kind::advance, time}, {Kind::key, 0, 26, 1},
        {Kind::pointer, 0, -1082130432, 0x3f800000}, {Kind::button, 0, 1},
        {Kind::frame}, {Kind::key, 0, 26}, {Kind::button, 0, 129}, {Kind::resume, time + 1},
        {Kind::controls, 0, 1, 0}, {Kind::key, 0, SDL_SCANCODE_G, 1},
        {Kind::controls, 0, 1, 1}, {Kind::pointer, 0, 0x3f800000, 0},
        {Kind::controls, 0, 1, 0}, {Kind::key, 0, SDL_SCANCODE_X, 1},
        {Kind::modern, 0, 1}, {Kind::instruments, 0, 2}, {Kind::controls}
    }};
    for (unsigned level = 0; level < 12; ++level) {
        slot.level = level;
        if (level) slot.events.push_back({Kind::transition, time + level, int(level)});
        slot.write(path);
        const auto loaded = SaveSlot::read(path);
        require(loaded.level == level && slot.name == loaded.name && loaded.female &&
                loaded.difficulty == 3 && loaded.events.size() == slot.events.size(), "Slot metadata");
        for (std::size_t i = 0; i < loaded.events.size(); ++i) {
            const auto& a = slot.events[i];
            const auto& b = loaded.events[i];
            require(a.kind == b.kind && a.time == b.time && a.a == b.a && a.b == b.b, "Changed event");
        }
    }
    const auto original = read_bytes(path);
    const auto fail = [&](SaveSlot invalid) {
        expect_rejection<std::runtime_error>([&] { invalid.write(path); }, "Invalid save accepted");
        require(read_bytes(path) == original, "Failed write damaged previous save");
    };
    auto duplicate = slot;
    duplicate.append({Kind::cellAnimations});
    duplicate.append({Kind::cellAnimations});
    fail(duplicate);
    for (const auto& event : std::vector<SessionEvent>{
             {Kind::reset, 10}, {Kind::transition, time + 12, 12}, {Kind::advance, UINT64_MAX},
             {Kind::key, 0, -1}, {Kind::key, 0, 1, 1}, {Kind::key, 0, 26, 2},
             {Kind::pointer, 0, 0, 0x7f800000},
             {Kind::controls, 0, 0, 1}, {Kind::controls, 0, 1, 2}, {Kind::controls, 0, -1, 0},
             {Kind::key, 0, SDL_SCANCODE_G, 1},
             {Kind::modern, 0, 3}, {Kind::modern, 0, -1}, {Kind::modern, 0, 1, 1},
             {Kind::instruments, 0, 3}, {Kind::instruments, 0, -1}, {Kind::instruments, 0, 1, 1},
             {Kind::cellAnimations, 1}, {Kind::cellAnimations, 0, 1}, {Kind::cellAnimations, 0, 0, 1},
             {Kind::key, 0, SDL_SCANCODE_KP_PLUS, 1},
             {Kind::button, 0, 3}, {Kind::frame, 1}, {static_cast<Kind>(255)}}) {
        auto invalid = slot;
        invalid.events.push_back(event);
        fail(invalid);
    }
    auto invalid = slot;
    invalid.level = 8;
    fail(invalid);
    invalid = slot;
    invalid.events.clear();
    fail(invalid);
    invalid = slot;
    invalid.difficulty = 0;
    fail(invalid);
    for (const auto* name : {"", "  ", "../A", "123456789012345678901"}) {
        invalid = slot;
        invalid.name = name;
        fail(invalid);
    }
    for (unsigned i = 0; i < 128; ++i) {
        slot.write(path);
        slot = SaveSlot::read(path);
    }
    require(read_bytes(path) == original, "Journal drift");
}
}

int main() try {
    const Scratch scratch;
    const auto path = scratch.directory / "slot";
    check_layout(path);
    round_trip(path);
    require(std::distance(fs::directory_iterator(scratch.directory), fs::directory_iterator{}) == 1,
            "Staging data not released");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
