#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace woe {
struct CellSpriteInstance {
    static constexpr unsigned node_type = 1;
    std::array<std::uint8_t, 7> raw;
    std::int32_t x() const { return raw[0] * 65536 + 32768; }
    std::int32_t y() const { return raw[1] * 65536 + 32768; }
    std::uint16_t base() const { return raw[4] | (raw[5] << 8); }
    std::uint8_t group() const { return raw[6]; }
    unsigned image() const { return base() + group(); }
};

struct EntitySpriteInstance {
    static constexpr unsigned node_type = 4;
    std::array<std::uint8_t, 34> raw;
    std::int32_t x() const;
    std::int32_t y() const;
    std::uint16_t base() const { return raw[13] | (raw[14] << 8); }
    std::uint8_t cell_x() const { return raw[2]; }
    std::uint8_t cell_y() const { return raw[6]; }
    std::uint8_t direction_selector() const { return raw[8]; }
    std::uint8_t dispatch() const { return raw[15]; }
    std::uint8_t flags() const { return raw[16]; }
    std::uint8_t group() const { return raw[17]; }
    std::uint8_t effect() const { return raw[19]; }
    std::uint8_t orientation() const { return raw[18]; }
};

struct PanelInstance {
    std::array<std::uint8_t,9> raw;
    unsigned slot() const { return raw[4] | (unsigned(raw[5]) << 8); }
};

struct GroundObject {
    static constexpr unsigned node_type = 5;
    std::array<std::uint8_t, 3> raw; // ID, cell X, cell Y in level list order.
    unsigned id() const { return raw[0]; }
    std::int32_t x() const { return raw[1] * 65536 + 32768; }
    std::int32_t y() const { return raw[2] * 65536 + 32768; }
};

struct LevelInstances {
    std::vector<PanelInstance> panels;
    std::vector<CellSpriteInstance> cells;
    std::vector<EntitySpriteInstance> entities;
    std::vector<GroundObject> ground;
};

LevelInstances decode_instances(const std::vector<std::uint8_t>& decoded);
}
