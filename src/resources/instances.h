#pragma once

#include "resources/dos_data.h"
#include <vortex/core/frame_sequence.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
class GameRandom;

struct CellSpriteInstance {
    static constexpr unsigned node_type = 1;
    std::array<std::uint8_t, 7> raw;
    std::int32_t x() const { return raw[0] * 65536 + 32768; }
    std::int32_t y() const { return raw[1] * 65536 + 32768; }
    std::uint16_t base() const { return dos_data::word(raw, 4); }
    std::uint8_t group() const { return raw[6]; }
    unsigned image() const { return base() + group(); }
    // D8A4h. A fixed placement can have a nonzero offset in +6.
    bool animated() const { return raw[3] > 1; }
    bool random_frame() const { return animated() && raw[2] > 1; }
    unsigned frame_count() const;
    void advance_animation(GameRandom& random);
private:
    unsigned random_bits() const;
};

enum class ActorSequence { idle, walk, attack };

struct ActorFrames {
    std::uint16_t first;
    unsigned count;
    bool directional;
};

struct EntitySpriteInstance {
    static constexpr unsigned node_type = 4;
    std::array<std::uint8_t, 34> raw;
    std::int32_t x() const;
    std::int32_t y() const;
    std::uint16_t base() const { return dos_data::word(raw, 13); }
    std::uint8_t cell_x() const { return raw[2]; }
    std::uint8_t cell_y() const { return raw[6]; }
    std::uint8_t direction_selector() const { return raw[8]; }
    std::uint8_t infrared_selector() const { return raw[0x0c]; }
    std::uint8_t dispatch() const { return raw[15]; }
    std::uint8_t flags() const { return raw[16]; }
    std::uint8_t group() const { return raw[17]; }
    std::uint8_t effect() const { return carried_item(); }
    std::uint8_t orientation() const { return raw[18]; }
    std::uint8_t state() const { return dispatch() & 7; }
    bool allied() const { return (flags() & 0x80) != 0; }
    std::uint8_t carried_item() const { return raw[0x13]; }
    std::uint8_t vitality() const { return raw[0x14]; }
    std::uint8_t movement_repeats() const { return raw[0x15]; }
    std::uint16_t action_timer() const { return dos_data::word(raw, 0x16); }
    std::uint16_t direction_timer() const { return dos_data::word(raw, 0x18); }
    void set_action_timer(std::uint16_t value) { set_word(0x16,value); }
    void set_direction_timer(std::uint16_t value) { set_word(0x18,value); }
    std::uint8_t attack_selector() const { return raw[0x1a]; }
    std::uint8_t state4_limit() const { return raw[0x1b]; }
    void set_position(std::int32_t x, std::int32_t y) {
        set_dword(0, static_cast<std::uint32_t>(x));
        set_dword(4, static_cast<std::uint32_t>(y));
    }
    void set_door_link(std::uint32_t offset) { set_dword(0x1c,offset); }
    void set_contact_cell(std::uint16_t cell) { set_word(0x20,cell); }
    std::uint32_t door_link() const;
    std::uint16_t contact_cell() const { return dos_data::word(raw, 0x20); }
    // +0Ch remains opaque. Preserve it in raw with the rest of the DOS record.
    ActorFrames frames(ActorSequence sequence) const;
    ActorFrames current_frames() const;
    vortex::SampledFrame<std::uint8_t> animation_step(bool cycle,bool action);
    void advance_animation(bool cycle,bool action) { animation_step(cycle,action).advance(); }
private:
    void set_dword(unsigned offset, std::uint32_t value) {
        set_word(offset, static_cast<std::uint16_t>(value));
        set_word(offset + 2, static_cast<std::uint16_t>(value >> 16));
    }
    void set_word(unsigned offset,std::uint16_t value) {
        raw[offset]=static_cast<std::uint8_t>(value);
        raw[offset+1]=static_cast<std::uint8_t>(value>>8);
    }
};

struct PanelInstance {
    static constexpr unsigned stride = 9;
    std::array<std::uint8_t, stride> raw;
    unsigned slot() const { return dos_data::word(raw, 4); }
    std::optional<std::size_t> next() const {
        return raw[6]==0xff ? std::nullopt : std::optional<std::size_t>{raw[6]};
    }
};

struct GroundObject {
    static constexpr unsigned node_type = 5;
    std::array<std::uint8_t, 3> raw; // ID, cell X, cell Y in level list order.
    // Only devices deployed during this visit are registered by the host.
    std::uint8_t deviceCounter{};
    unsigned id() const { return raw[0]; }
    std::int32_t x() const { return raw[1] * 65536 + 32768; }
    std::int32_t y() const { return raw[2] * 65536 + 32768; }
};

struct LevelInstances {
    std::vector<PanelInstance> panels;
    std::vector<CellSpriteInstance> cells;
    // The DOS ordinal is the stable actor ID within this level. Keep file order.
    std::vector<EntitySpriteInstance> entities;
    std::vector<GroundObject> ground;
    std::uint32_t actorEndOffset{}; // End of the actor list relative to the DOS instance payload.
};

LevelInstances decode_instances(const std::vector<std::uint8_t>& decoded);
}
