#include "resources/level.h"

#include <stdexcept>

namespace woe {
std::vector<Sprite> decode_sprites(const std::vector<std::uint8_t>& bank,
                                  const std::vector<std::uint8_t>& table) {
    if (table.empty() || table.size() % 4 || table.size() > 0x1000)
        throw std::runtime_error("Invalid sprite table size");
    const auto sprite_count = table.size() / 4;

    auto offset = [&](std::size_t slot) {
        std::uint32_t value = 0;
        for (unsigned byte = 0; byte < 4; ++byte)
            value |= std::uint32_t{table[slot * 4 + byte]} << (8 * byte);
        return value;
    };
    if (offset(0) != 0) throw std::runtime_error("Invalid first sprite offset");
    std::vector<Sprite> sprites(sprite_count, Sprite{});
    for (std::size_t i = 0; i < sprite_count; ++i) {
        std::size_t pos = offset(i);
        const std::size_t end = i + 1 == sprite_count ? bank.size() : offset(i + 1);
        if (pos >= end || end > bank.size()) throw std::runtime_error("Invalid sprite range");
        auto next = [&]() {
            if (pos == end) throw std::runtime_error("Truncated sprite column");
            return bank[pos++];
        };
        for (unsigned column = 0; column < 64; ++column) {
            const unsigned header = next();
            unsigned row = 0, count = 64;
            if (header != 0x40) {
                if (header < 0x80 || header > 0xc0)
                    throw std::runtime_error("Unknown sprite column header");
                row = header - 0x80;
                count = next();
                if (row + count > 64 || (count == 0 && row != 64))
                    throw std::runtime_error("Invalid sprite span");
            }
            const unsigned x = column % 2 ? 32 + column / 2 : 31 - column / 2;
            for (unsigned y = row; y < row + count; ++y)
                sprites[i][y * 64 + x] = next();
        }
        if (pos != end) throw std::runtime_error("Trailing sprite bytes");
    }
    return sprites;
}

std::vector<Sprite> Level::sprites() const {
    auto pos = first_end_;
    skip_level_separator(resource_, pos);
    auto bank = decode_level_stream(resource_, 0x96000, pos);
    skip_level_separator(resource_, pos);
    auto table = decode_level_stream(resource_, 0x1000, pos);
    return decode_sprites(bank, table);
}
}
