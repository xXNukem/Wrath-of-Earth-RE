#include "resources/level.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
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

woe::Level load_fixture(const Bytes& decoded, std::uint64_t library_size) {
    Codes codes;
    for (auto byte : decoded) codes.put(byte);
    codes.put(256);
    codes.bytes.push_back(0xcc); // opaque trailing data
    Bytes directory(27);
    directory[0] = 1;
    for (unsigned i = 0; i < 4; ++i) directory[2 + i] = codes.bytes.size() >> (8 * i);
    directory[10] = 27;
    directory[14] = directory[15] = directory[16] = '0';
    const auto path = "im003-synthetic.rsc";
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(directory.data()), directory.size());
    out.write(reinterpret_cast<const char*>(codes.bytes.data()), codes.bytes.size());
    out.close();
    check(bool(out));
    woe::RscArchive archive(path);
    rejects<std::out_of_range>([&] { woe::Level::load(archive, 12, library_size); });
    return woe::Level::load(archive, 0, library_size);
}
}

int main() try {
    decoder_test();
    Bytes decoded(0x29c01, 0xff);
    decoded[0x27fff] = 27;
    decoded.back() = 0x7d;
    std::fill_n(decoded.begin() + 0x29800, 4, 0);
    decoded[0x29801] = 0x10;
    auto level = load_fixture(decoded, 8192);
    check(level.decoded() == decoded && level.resource().back() == 0xcc);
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
