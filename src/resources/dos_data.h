#pragma once

#include <cstddef>
#include <cstdint>

namespace woe::dos_data {
// File offset of FS in the reference WOE.EXE image.
inline constexpr unsigned fs_base = 0xf9c0;

// Byte offsets into a decoded vector or a fixed record. A truncated field
// throws std::out_of_range. No alignment or host byte order is assumed.
template<class Bytes>
constexpr std::uint16_t word(const Bytes& data, std::size_t offset) {
    const unsigned low = data.at(offset);
    return static_cast<std::uint16_t>(low | (unsigned{data.at(offset + 1)} << 8));
}

template<class Bytes>
constexpr std::uint32_t dword(const Bytes& data, std::size_t offset) {
    const auto low = word(data, offset);
    return low | (std::uint32_t{word(data, offset + 2)} << 16);
}

// Emulate signed byte comparisons without an out-of-range conversion to int8_t.
constexpr std::int8_t signed_byte(std::uint8_t value) {
    return static_cast<std::int8_t>(value < 128 ? value : int(value) - 256);
}

// Normal HUD strings use 44 glyphs and three formatting codes before FFh.
constexpr bool text_code(int code) {
    return (code >= 0 && code < 44) || (code >= 0xfc && code < 0xff);
}
}
