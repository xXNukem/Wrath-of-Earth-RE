#include "resources/hud_bank.h"
#include "resources/hud_screen.h"
#include "resources/level_stream.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
using Bytes = std::vector<std::uint8_t>;

std::uint32_t bank_offset(const Bytes& data, std::size_t pos) {
    return std::uint32_t(data.at(pos)) | (std::uint32_t(data.at(pos+1)) << 8) |
        (std::uint32_t(data.at(pos+2)) << 16) | (std::uint32_t(data.at(pos+3)) << 24);
}

HudPiece decode_piece(const Bytes& bank, std::size_t commands, std::size_t pixels,
                      std::size_t end, unsigned bits) {
    if (commands >= pixels || pixels >= end || end > bank.size())
        throw std::runtime_error("Invalid HUD piece offsets");

    HudPiece piece;
    piece.bits_per_index = bits;
    unsigned plane = 0, x = 0, y = 0;
    std::size_t covered = 0;
    auto command = [&]() {
        if (commands >= pixels) throw std::runtime_error("Truncated HUD piece commands");
        return bank[commands++];
    };
    for (;;) {
        const auto skip = command();
        if (skip == 0xff) break;
        if (skip == 0xfd || skip == 0xfe) {
            x = skip == 0xfd ? x + 4 : ++plane;
            if (plane >= 4 || x >= HudScreen::width)
                throw std::runtime_error("HUD column outside VGA plane");
            y = 0;
        } else {
            const unsigned length = command();
            y += skip;
            if (!length || y + length > HudScreen::height)
                throw std::runtime_error("Invalid HUD vertical run");
            piece.runs.push_back({x, y, length, covered});
            covered += length;
            y += length;
            piece.height = std::max(piece.height, y);
        }
        piece.width = std::max(piece.width, x + 1);
    }
    const auto byte_count = bits == 8 ? covered : (covered + 1) / 2;
    if (plane != 3 || commands != pixels || byte_count != end - pixels)
        throw std::runtime_error("HUD piece coverage and payload disagree");
    if (bits == 8) {
        piece.indices.assign(bank.begin() + pixels, bank.begin() + end);
    } else {
        piece.indices.reserve(covered);
        for (std::size_t i = 0; i < covered; ++i)
            piece.indices.push_back((bank[pixels + i / 2] >> ((i % 2) * 4)) & 15);
    }
    return piece;
}
}

HudBank HudBank::load(RscArchive& archive) {
    const auto packed = archive.read("999");
    std::size_t pos = 0;
    const auto sprites = decode_level_stream(packed, 0x28000, pos);
    skip_level_separator(packed, pos);
    const auto offsets = decode_level_stream(packed, 0x400, pos);
    skip_level_separator(packed, pos);
    const auto bank = decode_level_stream(packed, 0x28000, pos);
    if (pos < packed.size()) skip_level_separator(packed, pos);
    if (pos != packed.size()) throw std::runtime_error("Trailing HUD bank data");

    HudBank result;
    result.sprites = decode_sprites(sprites, offsets);
    if (bank_offset(bank, 0) != result.pieces.size() * 8)
        throw std::runtime_error("Invalid HUD piece directory");
    for (std::size_t i = 0; i < result.pieces.size(); ++i) {
        const auto end = i + 1 == result.pieces.size() ? bank.size() : bank_offset(bank, 8*i + 8);
        // BA58h / C0D4h consume bytes. BB74h alternates low and high nibbles
        // continuously across runs, columns and planes.
        const bool full_byte = (i >= 28 && i <= 30) || (i >= 47 && i <= 61);
        result.pieces[i] = decode_piece(bank, bank_offset(bank, 8*i), bank_offset(bank, 8*i+4),
                                        end, full_byte ? 8 : 4);
    }
    return result;
}
}
