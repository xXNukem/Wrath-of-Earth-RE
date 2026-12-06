#include "resources/level.h"
#include "resources/rsc_archive.h"

#include <stdexcept>
#include <string>

namespace woe {
namespace {
constexpr unsigned refs_start = 0x29800;
constexpr unsigned slot_count = 256;
constexpr unsigned block_size = 4096;
}

Level Level::load(RscArchive& archive, unsigned number, std::uint64_t library_size) {
    if (number >= 12) throw std::out_of_range("Unknown level number");
    std::string name = "000";
    name[2] = "0123456789AB"[number];
    Level level;
    level.resource_ = archive.read(name);
    // Native allocation guard, independent of the two identified DOS blocks.
    level.decoded_ = decode_level_stream(level.resource_, 16 * 1024 * 1024, level.first_end_);
    if (level.decoded_.size() < refs_start + 4 * slot_count)
        throw std::runtime_error("Incomplete decoded level blocks");
    for (unsigned slot = 0; slot < slot_count; ++slot) {
        const auto offset = level.library_offset(slot);
        if (offset && (*offset % block_size || std::uint64_t{*offset} + block_size > library_size))
            throw std::runtime_error("Invalid level library reference");
    }
    return level;
}

std::uint8_t Level::attribute(unsigned x, unsigned y, unsigned plane) const {
    if (x >= 128 || y >= 128 || plane >= 10)
        throw std::out_of_range("Invalid level attribute coordinates");
    return decoded_.at((plane / 2) * 0x8000 + y * 256 + (plane % 2) * 128 + x);
}

std::optional<std::uint32_t> Level::library_offset(unsigned slot) const {
    if (slot >= slot_count) throw std::out_of_range("Invalid level library slot");
    const auto start = refs_start + 4 * slot;
    std::uint32_t offset = 0;
    for (unsigned i = 0; i < 4; ++i)
        offset |= std::uint32_t{decoded_.at(start + i)} << (8 * i);
    if (offset == UINT32_MAX) return std::nullopt;
    return offset;
}
}
