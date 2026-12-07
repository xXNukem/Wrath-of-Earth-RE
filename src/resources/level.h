#pragma once

#include "resources/sprites.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
class RscArchive;

// Decode the first MSB-first level stream through code 256.
std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit);

std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit, std::size_t& position);
std::vector<std::uint8_t> read_panorama_stream(const std::vector<std::uint8_t>& input,
                                               std::size_t first_end);

void skip_level_separator(const std::vector<std::uint8_t>& input, std::size_t& position);

class Level {
public:
    static Level load(RscArchive& archive, unsigned number, std::uint64_t library_size);
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;
    std::optional<std::uint32_t> library_offset(unsigned slot) const;
    std::vector<Sprite> sprites() const;
    auto panorama_stream() const { return read_panorama_stream(resource_, first_end_); }
    const auto& decoded() const { return decoded_; }
    const auto& resource() const { return resource_; }

private:
    Level() = default;
    std::size_t first_end_ = 0;
    std::vector<std::uint8_t> resource_;
    std::vector<std::uint8_t> decoded_;
};
}
