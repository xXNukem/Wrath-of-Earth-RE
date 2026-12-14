#pragma once

#include "resources/level_data.h"
#include "resources/sound.h"
#include "player/inventory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace woe {
class Level;

struct WallTarget {
    int x, y;
    unsigned face;
};

enum class Interaction { none, open, talk, pickup, activate, use };

struct UseTargets {
    std::optional<std::size_t> door;
    std::optional<WallTarget> wall;
    std::vector<std::size_t> centeredPanels{};
    unsigned eventId = 0xff;
    std::vector<std::size_t> centeredCells{};
    std::optional<std::array<unsigned,2>> projectileCell{};
    std::optional<unsigned> speaker{};
};

// The host indexes the sixth stream's LE16 event directory by byte offset.
enum class ScriptEvent : unsigned { periodic = 0, itemUse = 2, projectile = 4, use = 6, object = 8, pickup = 0x0c, drop = 0x0e, enterCell = 0x10, initialize = 0x12, pickupHint = 0x14 };

enum class HudOpcode { useHand=5, message=0x1a, wait=0x20, restore, screen, redraw, portrait, line, text, finish=0x29, whiteFlash, movie, effect=0x2c, speech=0x37, finale=0x38, scroll, transitionFade, conversation };
struct HudCommand {
    HudOpcode op;
    std::array<unsigned,5> args{};
    unsigned duration{};
    std::vector<std::uint8_t> glyphs{};
    Sound sound() const {
        if (op == HudOpcode::conversation) return {std::uint16_t(args[0]), 0, SoundKind::conversation};
        if (op == HudOpcode::speech) return Sound::speech(args[0]);
        return {std::uint16_t(args[0]), std::uint8_t(args[1])};
    }
};

struct ScriptItems {
    std::reference_wrapper<Inventory> inventory;
    std::reference_wrapper<const ItemCatalog> catalog;
};

struct ScenarioState {
    std::array<std::uint8_t,1024> variables{};
    std::uint8_t showCountdown{}; // FS:04E1
    std::uint8_t pickupHint{}; // FS:4BC0, assigned by instruction 2Eh.
};

struct TexturePatch {
    unsigned destination, x, y, digit, source;
    bool operator==(const TexturePatch& other) const {
        return destination==other.destination && x==other.x && y==other.y &&
               digit==other.digit && source==other.source;
    }
};

// Publish host actions only after the bytecode event has returned successfully.
struct ScriptEffects {
    bool handledUse{};
    bool nextLevel{};
    std::optional<CameraPose> reposition;
    std::vector<HudCommand> hud;
    std::vector<std::int8_t> playerDamage;
};

class LevelScript {
public:
    explicit LevelScript(const LevelData& level);
    ScriptEffects run(ScriptEvent event, const UseTargets& targets, CameraPose pose,
                      Level& level, std::vector<PanelInstance>& panels, ScenarioState& session, const ScriptItems* items,
                      bool environmentSample);
    // Execute the same predicates and staged writes without publishing any changes.
    Interaction preview(ScriptEvent, const UseTargets&, CameraPose, Level&, std::vector<PanelInstance>&,
                        ScenarioState&, const ScriptItems*);
    const auto& patches() const { return patches_; }
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;

private:
    class Execution;
    std::vector<TexturePatch> patches_;
    std::vector<std::uint8_t> code_;
    std::array<std::uint8_t, 128 * 128> appearance_, passage_;
};
}
