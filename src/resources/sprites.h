#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace woe {
// Row-major palette indices. Zero is transparent.
using Sprite = std::array<std::uint8_t, 64 * 64>;
std::vector<Sprite> decode_sprites(const std::vector<std::uint8_t>& bank,
                                  const std::vector<std::uint8_t>& table);
}
