#pragma once

#include "resources/level_data.h"
#include <array>
#include <optional>

namespace woe {
struct WallTarget {
    int x, y;
    unsigned face;
};

struct UseTargets {
    std::optional<std::size_t> door;
    std::optional<WallTarget> wall;
};

// The host indexes the sixth stream's LE16 event directory by byte offset.
enum class ScriptEvent : unsigned { periodic = 0, use = 6, initialize = 0x12 };

enum class HudOpcode { message=0x1a, wait=0x20, restore, screen, redraw, portrait, line, text };
struct HudCommand {
    HudOpcode op;
    std::array<unsigned,5> args{};
    unsigned duration{};
    std::vector<std::uint8_t> glyphs;
};

// Publish host actions only after the bytecode event has returned successfully.
struct ScriptEffects {
    bool handledUse{};
    bool nextLevel{};
    std::optional<CameraPose> reposition;
    std::vector<HudCommand> hud;
};

class LevelScript {
public:
    explicit LevelScript(const LevelData& level);
    ScriptEffects run(ScriptEvent event, std::optional<WallTarget> target, std::vector<PanelInstance>& panels);
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;

private:
    class Execution;
    std::vector<std::uint8_t> code_;
    std::array<std::uint8_t, 128 * 128> appearance_, passage_;
    std::array<std::uint8_t, 1024> variables_{};
};
}
