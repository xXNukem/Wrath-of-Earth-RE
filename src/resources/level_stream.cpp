#include "resources/level_stream.h"

#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
class CodeReader {
public:
    CodeReader(const std::vector<std::uint8_t>& input, std::size_t start) : input_(input), index_(start) {}
    std::size_t end() const { return index_ + (remaining_ != 8); }

    std::uint32_t next(unsigned width) {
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

private:
    const std::vector<std::uint8_t>& input_;
    std::size_t index_ = 0;
    unsigned remaining_ = 8;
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
    constexpr unsigned end = 256, grow = 257, reset = 258, first_phrase = 259;
    std::vector<Phrase> table;
    std::vector<std::uint8_t> output;
    std::vector<std::uint8_t> reversed;
    CodeReader bits(input, position);
    unsigned width = 9;
    std::uint32_t previous = end;
    std::uint8_t first = 0;
    for (;;) {
        const auto code = bits.next(width);
        if (code == end) {
            position = bits.end();
            return output;
        }
        if (code == grow) {
            if (width == 32) throw std::runtime_error("Level code exceeds native index width");
            ++width;
            continue;
        }
        if (code == reset) {
            table.clear();
            previous = end;
            width = 9;
            continue;
        }
        const auto next = first_phrase + table.size();
        if (code > next || (code == next && previous == end))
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
        if (previous != end) table.push_back({previous, first});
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
        unsigned width = 9;
        for (;;) {
            const auto code = bits.next(width);
            if (code == 256) break;
            if (code == 258) width = 9;
            if (code == 257 && ++width > 32) throw std::runtime_error("Invalid level code width");
        }
        position = bits.end();
    }
}

std::vector<std::uint8_t> read_panorama_stream(const std::vector<std::uint8_t>& input, std::size_t first_end) {
    return read_following_stream(input, first_end, 3, 128 + 2 * 512 * 82 + 769);
}

}
