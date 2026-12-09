#pragma once

#include "resources/level_data.h"
#include <array>
#include <functional>
#include <optional>
#include <memory>

namespace woe {
struct WallTarget {
    int x, y;
    unsigned face;
};

struct UseTargets {
    std::optional<std::size_t> door;
    std::optional<WallTarget> wall;
    std::vector<std::size_t> centeredPanels;
};

// The host indexes the sixth stream's LE16 event directory by byte offset.
enum class ScriptEvent : unsigned { periodic = 0, use = 6, enterCell = 0x10, initialize = 0x12 };

enum class HudOpcode { message=0x1a, wait=0x20, restore, screen, redraw, portrait, line, text, finish=0x29, whiteFlash, movie, finale=0x38, scroll, transitionFade };
struct HudCommand {
    HudOpcode op;
    std::array<unsigned,5> args{};
    unsigned duration{};
    std::vector<std::uint8_t> glyphs;
};

// Inventory owns item counts and removals when it becomes available.
struct ScriptInventory {
    virtual ~ScriptInventory() = default;
    virtual unsigned count(unsigned id) const = 0;
    virtual void remove(unsigned id, bool all) noexcept = 0;
};

struct ScenarioState {
    std::array<std::uint8_t,1024> variables{};
    ScriptInventory* inventory{};
    // A live entity owner can supply the dispatch byte used by expression 1Ch.
    std::function<unsigned(const LevelData&,unsigned)> entityDispatch;
};

// Publish host actions only after the bytecode event has returned successfully.
struct ScriptEffects {
    bool handledUse{};
    bool nextLevel{};
    std::optional<CameraPose> reposition;
    struct Removal { unsigned id; bool all; };
    std::vector<Removal> removals;
    std::vector<HudCommand> hud;
};

class LevelScript {
public:
    explicit LevelScript(const LevelData& level);
    ScriptEffects run(ScriptEvent event, const UseTargets& targets, CameraPose pose,
                      const LevelData& level, std::vector<PanelInstance>& panels, ScenarioState& session);
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;

private:
    class Execution;
    std::vector<std::uint8_t> code_;
    std::array<std::uint8_t, 128 * 128> appearance_, passage_;
};
}
