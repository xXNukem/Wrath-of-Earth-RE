#pragma once
#include "player/player_state.h"
#include "player/sonar.h"
#include <vortex/core/graphics/grid_map.h>
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace woe {
enum class HudMode { search, attack, weapons, inventory, systems, automap, powerSave };
struct HudContact {
    int center, halfSize;
    bool friendly;
};
using HudPoint=vortex::MapCell;
inline constexpr vortex::GridMap fullMap{{128,128},{64,64},{32,32},2};
inline constexpr vortex::GridMap insetMap{{128,128},{16,16},{7,7},4};

enum class HudTextInk : std::uint8_t { normal=0x31, alternate=0x35 };

class HudPanelPlayback;
class Inventory;
class WeaponState;
struct WeaponSight;
class ShadeTables;
struct ItemCatalog;

struct HudShortcuts {
    enum Key { drop, use, clearMarks, mark, scan, radius, increase, decrease, interact, toggle, hold, count };
    std::array<int, count> codes{};
    std::array<std::string, count> names{};
    bool modern{}, active{}, pinned{};
    std::string action;
};

// Read-only presentation inputs. Text is the DOS glyph/control stream.
// Message identity restarts a portrait even if the speaker is unchanged.
// The message owner supplies the shared DOS random stream (2D44h).
struct HudReadouts {
    HudShortcuts shortcuts;
    bool female{};
    HudMode mode = HudMode::search;
    const PlayerState* player{};
    const Sonar* sonar{};
    const WeaponState* weapons{};
    const WeaponSight* sight{};
    const ShadeTables* shades{};
    bool rightHandMoves{};
    unsigned useHandFrames{}; // GS:A1FA, consumed by the right-hand drawing path.
    const Inventory* inventory{};
    const ItemCatalog* items{};
    std::optional<std::uint8_t> groundItem;
    bool pickupHint{}, speakerNearby{};
    const HudPanelPlayback* playback{};
    unsigned selectedSystem{};
    bool compact{};
    InstrumentStatus controller() const { return player ? player->hud_status() : InstrumentStatus::healthy; }
    InstrumentStatus radar() const { return player ? player->radar_status() : InstrumentStatus::healthy; }
    unsigned contrastRamp=1, brightness=100;
    std::optional<HudPoint> cursor;
    std::optional<HudContact> contact;
    HudTextInk messageInk=HudTextInk::normal;
    std::vector<std::uint8_t> message;
    struct Speaker { unsigned bank; std::uint64_t messageId; };
    std::optional<Speaker> speaker;
    std::optional<std::array<int,2>> face;
    std::optional<std::array<std::uint8_t,48*48>> noise;
    std::uint64_t noiseRevision{};
    std::function<std::uint8_t()> randomByte;
    // A replay can supply a captured DOS A6 plane. Gameplay reads the live level.
    std::function<std::uint8_t(unsigned,unsigned)> exploredCell;
    std::uint64_t explorationRevision{};
    std::uint32_t weaponGain{};
    bool alternateMarker{};
    int sceneRowOffset=-1; // (GS:16A5A + 20h) paragraphs / 16; resting value at 4802h.
    std::optional<HudPoint> mapOrigin;
    std::array<std::optional<HudPoint>,26> mapMarks{};
};
}
