#include "resources/level_stream.h"
#include "resources/level_data.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace woe {
namespace {
constexpr unsigned refs_start = 0x29800;
constexpr unsigned slot_count = 256;
constexpr unsigned block_size = 4096;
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
    const auto word = [&](unsigned pos) {
        return std::uint32_t(decoded_.at(pos)) | (std::uint32_t(decoded_.at(pos+1)) << 8);
    };
    return {word(start) | (word(start+2) << 16), word(start+4) | (word(start+6) << 16),
            static_cast<std::uint16_t>(word(start+8) & 4095)};
}

std::uint8_t LevelData::attribute(unsigned x, unsigned y, unsigned plane) const {
    if (x >= 128 || y >= 128 || plane >= 10)
        throw std::out_of_range("Invalid level attribute coordinates");
    return decoded_.at((plane / 2) * 0x8000 + y * 256 + (plane % 2) * 128 + x);
}

std::uint8_t& LevelData::attribute_byte(unsigned x,unsigned y,unsigned plane) {
    if (x>=128 || y>=128 || plane>=10) throw std::out_of_range("Invalid script attribute coordinates");
    return decoded_.at((plane/2)*0x8000+y*256+(plane%2)*128+x);
}
std::uint8_t& LevelData::face_material_byte(unsigned appearance,unsigned side,unsigned byte) {
    if (appearance>=256 || side>=4 || byte>=2) throw std::out_of_range("Invalid script face material");
    return decoded_.at(0x28800+8*appearance+2*side+byte);
}

std::optional<std::uint32_t> LevelData::library_offset(unsigned slot) const {
    if (slot >= slot_count) throw std::out_of_range("Invalid level library slot");
    const auto start = refs_start + 4 * slot;
    std::uint32_t offset = 0;
    for (unsigned i = 0; i < 4; ++i)
        offset |= std::uint32_t{decoded_.at(start + i)} << (8 * i);
    if (offset == UINT32_MAX) return std::nullopt;
    return offset;
}

unsigned LevelData::primary_material(int kind, unsigned appearance, unsigned side_word) const {
    // At animation phase zero a full wall uses the first face group of its 32-byte record.
    const auto offset = 0x28000 + (kind == 1 ? 32 * appearance : 0x800 + 8 * appearance) + side_word;
    return decoded_.at(offset) | (unsigned(decoded_.at(offset + 1)) << 8);
}

unsigned LevelData::secondary_material(unsigned appearance, unsigned side_word) const {
    // Each face selects a 1 KiB block, four per texture slot.
    const auto offset = 0x29000 + 8 * appearance + side_word;
    return decoded_.at(offset) | (unsigned(decoded_.at(offset + 1)) << 8);
}

std::vector<Sprite> LevelData::sprites() const {
    auto pos = first_end_;
    skip_level_separator(resource_, pos);
    auto bank = decode_level_stream(resource_, 0x96000, pos);
    skip_level_separator(resource_, pos);
    auto table = decode_level_stream(resource_, 0x1000, pos);
    auto images=decode_sprites(bank,table);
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
    const auto word=[&](std::size_t pos){return unsigned(bytes.at(pos)) | unsigned(bytes.at(pos+1))<<8;};
    const auto text=[&](unsigned pos){
        if (pos>=bytes.size()) throw std::runtime_error("Invalid map label offset");
        const auto start=bytes.begin()+pos;
        const auto end=std::find(start,bytes.end(),0xff);
        if (end==bytes.end()) throw std::runtime_error("Unterminated map label");
        if (std::any_of(start,end,[](auto code){return code>=44 && code<252;}))
            throw std::runtime_error("Invalid map label glyph");
        return MapLegend::Text(start,end);
    };
    MapLegend legend;
    if (word(0)==0xffff) return legend;
    legend.title=text(word(0));
    for (std::size_t pos=2;word(pos)!=0xffff;pos+=4)
        legend.places.push_back({bytes[pos],bytes[pos+1],text(word(pos+2))});
    return legend;
}

std::vector<std::uint8_t> LevelData::script_stream() const {
    return read_following_stream(resource_, first_end_, 5, 0x10000);
}

std::vector<std::uint8_t> LevelData::panorama_stream() const {
    return read_panorama_stream(resource_, first_end_);
}
}
