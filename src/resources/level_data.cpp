#include "resources/level_data.h"
#include "resources/dos_data.h"
#include "resources/level_stream.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace woe {
namespace {
constexpr unsigned refs_start = 0x29800;
constexpr unsigned slot_count = 256;
constexpr unsigned block_size = 4096;

std::size_t attribute_offset(unsigned x, unsigned y, unsigned plane, const char* error) {
    if (x >= 128 || y >= 128 || plane >= 10) throw std::out_of_range(error);
    // Each pair of attribute planes occupies the left and right halves of a row.
    return (plane / 2) * 0x8000 + y * 256 + (plane % 2) * 128 + x;
}
}

LevelData LevelData::load(RscArchive& archive, unsigned number, std::uint64_t library_size) {
    if (number >= level_count) throw std::out_of_range("Unknown level number");
    std::string name = "000";
    name[2] = "0123456789AB"[number];
    LevelData level;
    level.number_=number;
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
    level.instances_ = decode_instances(level.decoded_);
    for (const auto& cell : level.instances_.cells) {
        if (cell.animated() && cell.group() >= cell.frame_count())
            throw std::runtime_error("Invalid cell sprite initial phase");
    }
    for (const auto& actor:level.instances_.entities) {
        if (actor.dispatch()<4 || (actor.dispatch()>=8 && actor.dispatch()<=13)) {
            const auto sequence=actor.current_frames();
            if (actor.orientation()>7 || actor.group()>=std::max(1u,sequence.count))
                throw std::runtime_error("Invalid actor orientation or initial phase");
        }
    }
    return level;
}

CameraPose LevelData::start_pose() const {
    constexpr unsigned start = 0x28000 + 0x1c00 + 0x7818;
    return {dos_data::dword(decoded_, start), dos_data::dword(decoded_, start + 4),
            static_cast<std::uint16_t>(dos_data::word(decoded_, start + 8) & 4095)};
}

std::uint8_t LevelData::attribute(unsigned x, unsigned y, unsigned plane) const {
    return decoded_.at(attribute_offset(x, y, plane, "Invalid level attribute coordinates"));
}

std::uint8_t& LevelData::attribute_byte(unsigned x,unsigned y,unsigned plane) {
    return decoded_.at(attribute_offset(x, y, plane, "Invalid script attribute coordinates"));
}
std::uint8_t& LevelData::face_material_byte(unsigned appearance,unsigned side,unsigned byte) {
    if (appearance>=256 || side>=4 || byte>=2) throw std::out_of_range("Invalid script face material");
    return decoded_.at(0x28800+8*appearance+2*side+byte);
}

std::optional<std::uint32_t> LevelData::library_offset(unsigned slot) const {
    if (slot >= slot_count) throw std::out_of_range("Invalid level library slot");
    const auto start = refs_start + 4 * slot;
    const auto offset = dos_data::dword(decoded_, start);
    if (offset == UINT32_MAX) return std::nullopt;
    return offset;
}

unsigned LevelData::primary_material(int kind, unsigned appearance, unsigned side_word) const {
    // At animation phase zero a full wall uses the first face group of its 32-byte record.
    const auto offset = 0x28000 + (kind == 1 ? 32 * appearance : 0x800 + 8 * appearance) + side_word;
    return dos_data::word(decoded_, offset);
}

unsigned LevelData::secondary_material(unsigned appearance, unsigned side_word) const {
    // Each face selects a 1 KiB block, four per texture slot.
    const auto offset = 0x29000 + 8 * appearance + side_word;
    return dos_data::word(decoded_, offset);
}

std::vector<Sprite> LevelData::sprites() const {
    auto pos = first_end_;
    skip_level_separator(resource_, pos);
    auto bank = decode_level_stream(resource_, 0x96000, pos);
    skip_level_separator(resource_, pos);
    auto table = decode_level_stream(resource_, 0x1000, pos);
    auto images=decode_sprites(bank,table);
    for (const auto& cell : instances_.cells) {
        if (cell.image() >= images.size() || cell.base() + cell.frame_count() > images.size())
            throw std::runtime_error("Cell sequence exceeds the level sprite bank");
    }
    for (const auto& actor : instances_.entities) {
        for (auto sequence : {ActorSequence::idle, ActorSequence::walk, ActorSequence::attack}) {
            const auto frames=actor.frames(sequence);
            // Zero-length idle still displays phase zero (notably in level 008).
            const unsigned count=sequence==ActorSequence::idle ? std::max(1u,frames.count) : frames.count;
            if (frames.first + count*(frames.directional ? 8u : 1u) > images.size())
                throw std::runtime_error("Actor sequence exceeds the level sprite bank");
        }
    }
    return images;
}

MapLegend LevelData::map_legend() const {
    const auto bytes=read_following_stream(resource_,first_end_,4,0x10000);
    const auto text=[&](unsigned pos){
        if (pos>=bytes.size()) throw std::runtime_error("Invalid map label offset");
        const auto start=bytes.begin()+pos;
        const auto end=std::find(start,bytes.end(),0xff);
        if (end==bytes.end()) throw std::runtime_error("Unterminated map label");
        if (!std::all_of(start, end, dos_data::text_code))
            throw std::runtime_error("Invalid map label glyph");
        return MapLegend::Text(start,end);
    };
    MapLegend legend;
    const auto title = dos_data::word(bytes, 0);
    if (title == 0xffff) return legend;
    legend.title = text(title);
    for (std::size_t pos = 2; dos_data::word(bytes, pos) != 0xffff; pos += 4)
        legend.places.push_back({bytes[pos], bytes[pos + 1], text(dos_data::word(bytes, pos + 2))});
    return legend;
}

std::vector<std::uint8_t> LevelData::script_stream() const {
    return read_following_stream(resource_, first_end_, 5, 0x10000);
}

std::vector<std::uint8_t> LevelData::panorama_stream() const {
    return read_panorama_stream(resource_, first_end_);
}
}
