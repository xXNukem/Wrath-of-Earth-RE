#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace woe_test {
// FNV-1a in the order used by the DOS captures, independent of host byte order.
struct Digest {
    std::uint64_t value = 14695981039346656037ull;

    // HUD crops include 256 for the untouched backdrop. Keep the entire sample there.
    void sample(std::uint32_t v) { value = (value ^ v) * 1099511628211ull; }
    void byte(std::uint32_t v) { sample(v & 255); }
    void word(std::uint32_t v) {
        byte(v);
        byte(v >> 8);
    }

    template<class Bytes>
    void bytes(const Bytes& data) {
        for (auto v : data)
            byte(v);
    }
};

template<class Records>
std::uint64_t fingerprint(const Records& records) {
    Digest digest;
    for (const auto& record : records)
        digest.bytes(record.raw);
    return digest.value;
}

inline std::uint64_t rgb_digest(const std::vector<std::uint32_t>& pixels) {
    Digest digest;
    for (auto pixel : pixels) {
        digest.byte(pixel >> 24);
        digest.byte(pixel >> 16);
        digest.byte(pixel >> 8);
    }
    return digest.value;
}

// With the test palette the red channel carries the original VGA index.
inline std::uint64_t index_digest(const std::vector<std::uint32_t>& pixels) {
    Digest digest;
    for (auto pixel : pixels)
        digest.byte(pixel >> 24);
    return digest.value;
}

inline std::uint64_t hud_digest(const std::vector<std::uint32_t>& layer, int x0, int y0, int x1, int y1) {
    Digest digest;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            digest.sample(layer.at(320 * std::size_t(y) + std::size_t(x)));
    return digest.value;
}
}
