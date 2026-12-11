#pragma once
#include "world/level.h"
#include "resources/rsc_archive.h"
#include <fstream>
#include <stdexcept>

namespace level_fixture {
using Bytes = std::vector<std::uint8_t>;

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
