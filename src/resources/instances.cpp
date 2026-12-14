#include "resources/instances.h"
#include "resources/dos_data.h"
#include "resources/game_random.h"
#include "resources/item_catalog.h"

#include <vortex/core/frame_sequence.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
constexpr std::size_t directory = 0x29c00;
constexpr std::size_t payload = directory + 24;
constexpr std::size_t payload_size = 0x7800;

std::int32_t coordinate(std::uint32_t value) {
    return value <= INT32_MAX ? static_cast<std::int32_t>(value)
                              : -1 - static_cast<std::int32_t>(UINT32_MAX - value);
}

template<class Record>
std::vector<Record> read_list(const std::vector<std::uint8_t>& decoded, unsigned slot) {
    const auto descriptor = directory + slot * 6;
    const auto start = dos_data::dword(decoded, descriptor);

    const unsigned count = dos_data::word(decoded, descriptor + 4);
    constexpr auto stride = std::tuple_size<decltype(Record::raw)>::value;
    const auto length = count * stride;
    // The fourth descriptor has no successor. Unused payload follows its live records.
    if (start > payload_size || length > payload_size - start ||
        (slot < 3 && start + length != dos_data::dword(decoded, descriptor + 6)))
        throw std::runtime_error("Invalid level instance list bounds");

    std::vector<Record> records(count);
    auto cursor = decoded.begin() + payload + start;
    for (auto& record : records) {
        std::copy_n(cursor, stride, record.raw.begin());
        cursor += stride;
    }
    return records;
}
}

unsigned CellSpriteInstance::random_bits() const {
    if (raw[3] > 8) throw std::runtime_error("Invalid cell sprite random bit count");
    return raw[3];
}

unsigned CellSpriteInstance::frame_count() const {
    if (!animated()) return 1;
    return random_frame() ? 1u << random_bits() : raw[3];
}

void CellSpriteInstance::advance_animation(GameRandom& random) {
    if (!animated()) return;
    if (random_frame()) {
        // D8C6h uses the high bits of one gameplay draw, including repeats.
        const auto shift = 8 - random_bits();
        raw[6] = static_cast<std::uint8_t>(random.next() >> shift);
    } else {
        vortex::SampledFrame<std::uint8_t>{raw[6],true,raw[3]}.advance();
    }
}

std::int32_t EntitySpriteInstance::x() const { return coordinate(dos_data::dword(raw, 0)); }
std::int32_t EntitySpriteInstance::y() const { return coordinate(dos_data::dword(raw, 4)); }

std::uint32_t EntitySpriteInstance::door_link() const { return dos_data::dword(raw, 0x1c); }

ActorFrames EntitySpriteInstance::frames(ActorSequence sequence) const {
    const bool directional=direction_selector()==1;
    if (direction_selector()>1) throw std::runtime_error("Unknown actor sprite family");
    const unsigned views=directional ? 8 : 1;
    const unsigned idle=raw[0x0b], walk=raw[0x09];
    unsigned first=base(), count=idle;
    if (sequence==ActorSequence::walk) {
        first+=idle*views;
        count=walk;
    } else if (sequence==ActorSequence::attack) {
        first+=(idle+walk)*views;
        count=raw[0x0a];
    }
    if (first>UINT16_MAX) throw std::runtime_error("Invalid actor sprite base");
    return {static_cast<std::uint16_t>(first),count,directional && sequence!=ActorSequence::attack};
}

ActorFrames EntitySpriteInstance::current_frames() const {
    // N_NORM:2EB6 bypasses the state selector while waiting at a door.
    if (dispatch() & 8) return frames(ActorSequence::idle);
    switch (dispatch()) {
    case 0: return frames(ActorSequence::idle);
    case 1: case 2: return frames(ActorSequence::walk);
    case 3: return frames(ActorSequence::attack);
    case 4: case 5: {
        const auto attack=frames(ActorSequence::attack);
        const bool corpse=dispatch()==5;
        unsigned offset=attack.first-base()+attack.count+(corpse ? state4_limit() : 0u);
        // N_NORM:32D8h/32FCh accumulate the family-1 displacement in CL.
        if (direction_selector()==1) offset=std::uint8_t(offset);
        return {static_cast<std::uint16_t>(base()+offset),corpse ? 1u : state4_limit(),false};
    }
    default: throw std::runtime_error("Unsupported actor sprite state");
    }
}

vortex::SampledFrame<std::uint8_t> EntitySpriteInstance::animation_step(bool cycle,bool action) {
    const unsigned state=dispatch();
    // DA16h: the following actor decision consumes the terminal action ordinal.
    if (state==3 || state==4) return {raw[0x11],action,{}};
    const bool animated=state<=2 || (state>=8 && state<=13);
    return {raw[0x11],cycle && animated,(state==1 || state==2) ? raw[0x09] : raw[0x0b]};
}

LevelInstances decode_instances(const std::vector<std::uint8_t>& decoded) {
    if (decoded.size() < payload + payload_size)
        throw std::runtime_error("Truncated level instance block");
    LevelInstances result{read_list<PanelInstance>(decoded, 0), read_list<CellSpriteInstance>(decoded, 2),
                          read_list<EntitySpriteInstance>(decoded, 1), read_list<GroundObject>(decoded, 3),
                          dos_data::dword(decoded, directory + 12)};
    for (const auto& object : result.ground) {
        if (object.id() >= ItemCatalog::count || object.raw[1] >= 128 || object.raw[2] >= 128)
            throw std::runtime_error("Invalid ground object ID or cell");
    }
    return result;
}
}
