#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace woe {
// Events use logical controls after rebinding. Time is nanoseconds from
// session start, used only by reset, advance, transition and resume.
// Pointer a,b preserve the signed integer bit patterns of two binary32 deltas.
struct SessionEvent {
    // Controls records the input context (a = modern profile, b = HUD interaction).
    // Modern (001E) and instruments (001F onwards) record camera (0),
    // held cursor (1) or pinned cursor (2) in a. Keep their rules distinct
    // when appending live input to an older campaign.
    // Journals before the first such record retain the older visor indexing.
    // The cellAnimations marker enables the original shared RNG draws from
    // this point onwards, preserving any older prefix in the same journal.
    enum class Kind : std::uint8_t {
        reset, advance, key, pointer, button, frame, transition, resume,
        controls, modern, instruments, cellAnimations
    };
    Kind kind{};
    std::uint64_t time{};
    int a{}, b{};
};

// A portable journal of one campaign. The game replays into a candidate and
// verifies transitions before replacing live state. Both operations throw on
// invalid data or I/O errors. Write replaces the destination only on success.
struct SaveSlot {
    std::string name;
    unsigned difficulty = 1, level = 0;
    bool female = false;
    std::vector<SessionEvent> events;

    static constexpr std::size_t capacity = 8 * 1024 * 1024;
    bool full{};
    void append(SessionEvent event) {
        if (events.size() == capacity) full = true;
        else events.push_back(event);
    }
    void write(const std::filesystem::path& path) const;
    static SaveSlot read(const std::filesystem::path& path);
};

// Preview reads the protected header only. It cannot certify playability.
std::string slot_label(const std::filesystem::path& path, const std::string& empty = "EMPTY",
                       const std::string& damaged = "DAMAGED");
}
