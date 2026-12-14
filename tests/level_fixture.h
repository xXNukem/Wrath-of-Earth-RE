#pragma once
#include "world/level.h"
#include "resources/rsc_archive.h"
#include "resources/instances.h"
#include "world/camera_pose.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace level_fixture {
using Bytes = std::vector<std::uint8_t>;

inline woe::CameraPose center(unsigned x, unsigned y) {
    return {(x << 16) + 0x8000, (y << 16) + 0x8000, 0};
}

// These fixtures replace the whole instance directory with one short actor list.
// Its length and the two following offsets fit in the low bytes of the DOS fields.
inline Bytes with_actors(const woe::Level& world, const std::vector<woe::EntitySpriteInstance>& actors) {
    constexpr std::size_t directory = 0x29c00, records = directory + 24;
    constexpr std::size_t stride = 34;
    static_assert(woe::EntitySpriteInstance{}.raw.size() == stride);
    auto bytes = world.decoded();
    if (actors.size() > 255 / stride || bytes.size() < records + stride * actors.size())
        throw std::invalid_argument("Invalid actor fixture");

    std::fill(bytes.begin() + directory, bytes.begin() + records, 0);
    bytes[directory + 10] = static_cast<std::uint8_t>(actors.size());
    const auto length = static_cast<std::uint8_t>(stride * actors.size());
    bytes[directory + 12] = bytes[directory + 18] = length;
    auto next = bytes.begin() + records;
    for (const auto& actor : actors)
        next = std::copy(actor.raw.begin(), actor.raw.end(), next);
    return bytes;
}

class Codes {
public:
    void put(unsigned code, unsigned width = 9) {
        while (width) {
            if (used == 0) bytes.push_back(0);
            bytes.back() |= ((code >> --width) & 1u) << (7 - used);
            used = (used + 1) % 8;
        }
    }
    Bytes bytes;
private:
    unsigned used = 0;
};

inline woe::Level load_fixture(const Bytes& decoded, std::uint64_t library_size, const Bytes& tail = {0xcc},
                        const char* path = "im003-synthetic.rsc", unsigned number = 0,
                        std::shared_ptr<woe::ScenarioState> session = {}) {
    Codes codes;
    for (auto byte : decoded) codes.put(byte);
    codes.put(256);
    codes.bytes.insert(codes.bytes.end(), tail.begin(), tail.end());
    Bytes directory(27);
    directory[0] = 1;
    for (unsigned i = 0; i < 4; ++i) directory[2 + i] = codes.bytes.size() >> (8 * i);
    directory[10] = 27;
    directory[14] = directory[15] = '0';
    directory[16] = std::string("0123456789AB").at(number);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(directory.data()), directory.size());
    out.write(reinterpret_cast<const char*>(codes.bytes.data()), codes.bytes.size());
    out.close();
    if (!out) throw std::runtime_error("Could not write level fixture");
    woe::RscArchive archive(path);
    return woe::Level::load(archive, number, library_size, std::move(session));
}

inline Bytes scenario_tail(const Bytes& script) {
    Bytes tail;
    for (unsigned stream = 2; stream <= 6; ++stream) {
        Codes payload;
        if (stream == 6) for (auto byte : script) payload.put(byte);
        payload.put(256);
        tail.push_back(0xff);
        tail.insert(tail.end(), payload.bytes.begin(), payload.bytes.end());
    }
    return tail;
}

}
