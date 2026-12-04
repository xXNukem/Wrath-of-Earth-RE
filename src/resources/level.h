#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
class RscArchive;

// Decode the first MSB-first level stream through code 256.
std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit);

class Level {
public:
    static Level load(RscArchive& archive, unsigned number, std::uint64_t library_size);
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;
    std::optional<std::uint32_t> library_offset(unsigned slot) const;
    const auto& decoded() const { return decoded_; }
    const auto& resource() const { return resource_; }

private:
    Level() = default;
    std::vector<std::uint8_t> resource_;
    std::vector<std::uint8_t> decoded_;
};
}
