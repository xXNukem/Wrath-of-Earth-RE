#include "app/save_slot.h"

#include "app/bindings.h"

#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>

namespace woe {
namespace {
namespace fs = std::filesystem;
using Kind = SessionEvent::Kind;
using Header = std::array<std::uint8_t, 36>;
using Record = std::array<std::uint8_t, 10>;
using Checksum = std::array<std::uint8_t, 4>;
constexpr std::array<std::uint8_t, 5> signature{'W', 'O', 'E', 'J', 1};
constexpr auto maxEvents = SaveSlot::capacity;
constexpr std::uint64_t maxTime = 86400ULL * 1000000000;
constexpr std::uint32_t fnvOffset = 2166136261u;
static_assert(sizeof(int) == 4 && sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);

void verify(bool ok) {
    if (!ok) throw std::runtime_error("Invalid campaign journal");
}

template<class Bytes>
std::uint32_t checksum(const Bytes& data, std::uint32_t hash = fnvOffset) {
    for (auto byte : data) hash = (hash ^ byte) * 16777619u;
    return hash;
}

void put32(std::uint8_t* bytes, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes[i] = std::uint8_t(value >> (8 * i));
}

std::uint32_t get32(const std::uint8_t* bytes) {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) value |= std::uint32_t(bytes[i]) << (8 * i);
    return value;
}

int get_signed(const std::uint8_t* bytes) {
    const auto value = get32(bytes);
    return value <= 0x7fffffffu ? int(value) : -1 - int(~value);
}

template<class Bytes>
void write_bytes(std::ofstream& file, const Bytes& data) {
    file.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
}

template<class Bytes>
Bytes read_bytes(std::ifstream& file) {
    Bytes data{};
    file.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size()));
    verify(bool(file));
    return data;
}

void verify_header(const SaveSlot& slot, std::size_t count) {
    verify(!slot.full && count > 0 && count <= maxEvents && slot.level < 12 &&
           slot.difficulty >= 1 && slot.difficulty <= 3);
    verify(!slot.name.empty() && slot.name.size() <= 20 && slot.name.find_first_not_of(' ') != std::string::npos);
    for (char c : slot.name) verify(c == ' ' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'));
}

Header encode_header(const SaveSlot& slot) {
    Header header{};
    verify_header(slot, slot.events.size());
    std::copy(signature.begin(), signature.end(), header.begin());
    header[5] = std::uint8_t(slot.difficulty);
    header[6] = std::uint8_t(slot.level);
    header[7] = std::uint8_t(slot.female);
    put32(header.data() + 8, std::uint32_t(slot.events.size()));
    std::copy(slot.name.begin(), slot.name.end(), header.begin() + 12);
    return header;
}

std::uint32_t header_checksum(const Header& header) {
    std::array<std::uint8_t, 32> data{};
    std::copy_n(header.begin(), data.size(), data.begin());
    return checksum(data);
}

std::size_t decode_header(const Header& header, SaveSlot& slot) {
    verify(std::equal(signature.begin(), signature.end(), header.begin()) && header[7] <= 1);
    verify(get32(header.data() + 32) == header_checksum(header));
    slot.difficulty = header[5];
    slot.level = header[6];
    slot.female = header[7] != 0;
    const auto end = header.begin() + 32;
    const auto pad = std::find(header.begin() + 12, end, 0);
    verify(std::all_of(pad, end, [](auto byte) { return byte == 0; }));
    slot.name.assign(header.begin() + 12, pad);
    const auto count = get32(header.data() + 8);
    verify_header(slot, count);
    return count;
}

bool timed(Kind kind) {
    return kind == Kind::reset || kind == Kind::advance || kind == Kind::transition || kind == Kind::resume;
}

struct JournalCheck {
    std::uint64_t lastTime{};
    unsigned level{};
    bool first = true;
    bool modern{}, panel{}, cellAnimations{};

    void accept(const SessionEvent& event) {
        const auto kind = event.kind;
        if (first) verify(kind == Kind::reset && !event.time);
        first = false;
        if (timed(kind)) {
            if (kind != Kind::advance) panel = false;
            verify(event.time >= lastTime && event.time <= maxTime && event.b == 0);
            lastTime = event.time;
            if (kind == Kind::transition) {
                verify(event.a == int(level + 1) && event.a < 12);
                ++level;
            } else {
                verify(event.a == 0);
            }
            return;
        }
        verify(!event.time);
        switch (kind) {
        case Kind::key: {
            // Unbound keyboard presses use UNKNOWN to dismiss a modal page.
            static const Bindings logical;
            const bool modernKey = modern && (event.a == SDL_SCANCODE_G || event.a == SDL_SCANCODE_X);
            const bool instrument = panel && (event.a == SDL_SCANCODE_KP_PLUS ||
                                               event.a == SDL_SCANCODE_KP_MINUS || event.a == SDL_SCANCODE_K);
            verify(event.a < SDL_SCANCODE_COUNT && (modernKey || instrument || logical.action(event.a) == event.a) &&
                   (event.b == 0 || event.b == 1));
            break;
        }
        case Kind::pointer: {
            // Match the replay's one-million-unit limit, rejecting NaNs and
            // infinities before evaluating potentially invalid binary32 values.
            constexpr std::uint32_t maxMotion = 0x49742400;
            for (int bits : {event.a, event.b}) verify((std::uint32_t(bits) & 0x7fffffffu) <= maxMotion);
            break;
        }
        case Kind::button:
            verify(!event.b && (event.a == 1 || event.a == 2 || event.a == 129 || event.a == 130));
            break;
        case Kind::cellAnimations:
            verify(!cellAnimations && !event.a && !event.b);
            cellAnimations = true;
            break;
        case Kind::controls:
            verify((event.a == 0 && event.b == 0) || (event.a == 1 && (event.b == 0 || event.b == 1)));
            modern = event.a != 0;
            panel = false;
            break;
        case Kind::modern:
        case Kind::instruments:
            verify(event.a >= 0 && event.a <= 2 && !event.b);
            modern = true;
            panel = event.a != 0;
            break;
        case Kind::frame:
            verify((event.a == 0 || event.a == 1) && (event.b == 0 || event.b == 1));
            break;
        default: verify(false);
        }
    }
};

Record encode(const SessionEvent& event) {
    Record data{};
    data[0] = std::uint8_t(event.kind);
    if (timed(event.kind)) {
        data[1] = std::uint8_t(event.a);
        put32(data.data() + 2, std::uint32_t(event.time));
        put32(data.data() + 6, std::uint32_t(event.time >> 32));
    } else {
        put32(data.data() + 2, std::uint32_t(event.a));
        put32(data.data() + 6, std::uint32_t(event.b));
    }
    return data;
}

SessionEvent decode(const Record& data) {
    const auto kind = static_cast<Kind>(data[0]);
    if (timed(kind)) {
        const auto time = get32(data.data() + 2) | (std::uint64_t(get32(data.data() + 6)) << 32);
        return {kind, time, data[1], 0};
    }
    verify(!data[1]);
    return {kind, 0, get_signed(data.data() + 2), get_signed(data.data() + 6)};
}

std::uintmax_t file_size_for(std::size_t count) {
    return Header{}.size() + Record{}.size() * count + Checksum{}.size();
}

// Exclusive staging directory beside the destination keeps rename on one
// filesystem and avoids opening a stale temporary file from another process.
struct Staging {
    fs::path directory;
    fs::path file;

    explicit Staging(const fs::path& destination) {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        directory = destination;
        directory += ".writing-" + std::to_string(stamp);
        file = directory / "journal";
        if (!fs::create_directory(directory)) throw std::runtime_error("Save in progress");
    }
    ~Staging() {
        std::error_code ignored;
        fs::remove(file, ignored);
        fs::remove(directory, ignored);
    }
};
}

void SaveSlot::write(const std::filesystem::path& path) const {
    auto header = encode_header(*this);
    put32(header.data() + 32, header_checksum(header));
    const Staging staging(path);
    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(staging.file, std::ios::binary);
    write_bytes(file, header);
    auto hash = checksum(header);
    JournalCheck check;
    for (const auto& event : events) {
        check.accept(event);
        const auto data = encode(event);
        write_bytes(file, data);
        hash = checksum(data, hash);
    }
    verify(check.level == level);
    Checksum trailer{};
    put32(trailer.data(), hash);
    write_bytes(file, trailer);
    file.close();
    fs::rename(staging.file, path);
}

SaveSlot SaveSlot::read(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    const auto header = read_bytes<Header>(file);
    SaveSlot slot;
    const auto count = decode_header(header, slot);
    verify(fs::file_size(path) == file_size_for(count));
    slot.events.reserve(count);
    auto hash = checksum(header);
    JournalCheck check;
    for (std::size_t i = 0; i < count; ++i) {
        const auto data = read_bytes<Record>(file);
        hash = checksum(data, hash);
        const auto event = decode(data);
        check.accept(event);
        slot.events.push_back(event);
    }
    verify(check.level == slot.level && get32(read_bytes<Checksum>(file).data()) == hash);
    verify(file.peek() == std::ifstream::traits_type::eof() && !file.bad());
    return slot;
}

std::string slot_label(const std::filesystem::path& path, const std::string& empty, const std::string& damaged) {
    try {
        if (!fs::exists(path)) return empty;
        std::ifstream file(path, std::ios::binary);
        SaveSlot slot;
        const auto count = decode_header(read_bytes<Header>(file), slot);
        verify(fs::file_size(path) == file_size_for(count));
        return slot.name;
    } catch (const std::runtime_error&) {
        return damaged;
    }
}
}
