#include "resources/level.h"

#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
class CodeReader {
public:
    explicit CodeReader(const std::vector<std::uint8_t>& input) : input_(input) {}

    std::uint32_t next(unsigned width) {
        std::uint32_t code = 0;
        while (width) {
            if (index_ == input_.size()) throw std::runtime_error("Truncated level code");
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
    constexpr unsigned end = 256, grow = 257, reset = 258, first_phrase = 259;
    std::vector<Phrase> table;
    std::vector<std::uint8_t> output;
    std::vector<std::uint8_t> reversed;
    CodeReader bits(input);
    unsigned width = 9;
    std::uint32_t previous = end;
    std::uint8_t first = 0;
    for (;;) {
        const auto code = bits.next(width);
        if (code == end) return output;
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
}
