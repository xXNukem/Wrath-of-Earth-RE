#include "resources/level_stream.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
constexpr unsigned stream_end = 256, grow_width = 257, reset_table = 258, first_phrase = 259;
constexpr unsigned initial_width = 9;

class CodeReader {
public:
    CodeReader(const std::vector<std::uint8_t>& input, std::size_t start) : input_(input), index_(start) {}
    std::size_t end() const { return index_ + (remaining_ != 8); }

    // Both skipping and expanding a stream must consume width changes at
    // the same bit positions. Only the decoder needs to reset its dictionary.
    std::uint32_t next(const char* width_error) {
        auto code = read_bits(width_);
        while (code == grow_width) {
            if (width_ == 32) throw std::runtime_error(width_error);
            code = read_bits(++width_);
        }
        if (code == reset_table) width_ = initial_width;
        return code;
    }

private:
    std::uint32_t read_bits(unsigned width) {
        std::uint32_t code = 0;
        while (width) {
            if (index_ >= input_.size()) throw std::runtime_error("Truncated level code");
            const auto take = std::min(width, remaining_);
            remaining_ -= take;
            const auto bits = (input_[index_] >> remaining_) & ((1u << take) - 1);
            code = (code << take) | bits;
            width -= take;
            if (!remaining_) {
                remaining_ = 8;
                ++index_;
            }
        }
        return code;
    }

    const std::vector<std::uint8_t>& input_;
    std::size_t index_ = 0;
    unsigned remaining_ = 8;
    unsigned width_ = initial_width;
};

struct Phrase {
    std::uint32_t prefix;
    std::uint8_t last;
};
}

std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit) {
    std::size_t position = 0;
    return decode_level_stream(input, output_limit, position);
}

std::vector<std::uint8_t> decode_level_stream(const std::vector<std::uint8_t>& input,
                                              std::size_t output_limit, std::size_t& position) {
    std::vector<Phrase> table;
    std::vector<std::uint8_t> output;
    std::vector<std::uint8_t> reversed;
    CodeReader bits(input, position);
    std::uint32_t previous = stream_end;
    std::uint8_t first = 0;
    for (;;) {
        const auto code = bits.next("Level code exceeds native index width");
        if (code == stream_end) {
            position = bits.end();
            return output;
        }
        if (code == reset_table) {
            table.clear();
            previous = stream_end;
            continue;
        }
        const auto next = first_phrase + table.size();
        if (code > next || (code == next && previous == stream_end))
            throw std::runtime_error("Undefined level dictionary code");

        // For the as-yet unassigned code, expand previous + its first byte.
        reversed.clear();
        auto cursor = code;
        if (code == next) {
            reversed.push_back(first);
            cursor = previous;
        }
        while (cursor >= first_phrase) {
            const auto& phrase = table[cursor - first_phrase];
            reversed.push_back(phrase.last);
            cursor = phrase.prefix;
        }
        first = static_cast<std::uint8_t>(cursor);
        reversed.push_back(first);
        if (reversed.size() > output_limit - output.size())
            throw std::runtime_error("Decoded level exceeds output limit");
        output.insert(output.end(), reversed.rbegin(), reversed.rend());
        if (previous != stream_end) table.push_back({previous, first});
        previous = code;
    }
}

void skip_level_separator(const std::vector<std::uint8_t>& input, std::size_t& position) {
    unsigned padding = 0;
    while (position < input.size() && input[position] == 0 && padding < 9) {
        ++position;
        ++padding;
    }
    if (position >= input.size() || input[position++] != 0xff)
        throw std::runtime_error("Missing level stream separator");
}

std::vector<std::uint8_t> read_following_stream(const std::vector<std::uint8_t>& input,
                                                std::size_t position, unsigned following, std::size_t limit) {
    if (following == 0) throw std::invalid_argument("Expected a stream after the first");
    for (unsigned stream = 1; ; ++stream) {
        skip_level_separator(input, position);
        if (stream == following) return decode_level_stream(input, limit, position);
        // Locate the end code without allocating or expanding the intervening streams.
        CodeReader bits(input, position);
        while (bits.next("Invalid level code width") != stream_end) {}
        position = bits.end();
    }
}

std::vector<std::uint8_t> read_panorama_stream(const std::vector<std::uint8_t>& input, std::size_t first_end) {
    return read_following_stream(input, first_end, 3, 128 + 2 * 512 * 82 + 769);
}

}
