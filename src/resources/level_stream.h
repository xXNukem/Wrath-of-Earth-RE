#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace woe {
// Decode the first MSB-first level stream through code 256.
std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit);

std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit, std::size_t& position);
std::vector<std::uint8_t> read_following_stream(const std::vector<std::uint8_t>& input,
                                               std::size_t first_end, unsigned following, std::size_t limit);

std::vector<std::uint8_t> read_panorama_stream(const std::vector<std::uint8_t>& input, std::size_t first_end);

void skip_level_separator(const std::vector<std::uint8_t>& input, std::size_t& position);
}
