#pragma once
#include "resources/level_data.h"
#include "world/doors.h"
#include "world/level_script.h"
#include <utility>
namespace woe {
// Stored resources remain immutable. Scripts, doors and movement share live world state.
class Level : public LevelData {
public:
    static Level load(RscArchive&,unsigned number,std::uint64_t librarySize, std::shared_ptr<ScenarioState> session = {});
    LevelDoors doors;
    const auto& panels() const { return doors.panels(); }
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;
    std::optional<unsigned> requested_level() const { return requestedLevel_; }
    // A selected closed door or script action 05h consumes the use.
    bool update_interaction(unsigned ticks, bool use, const UseTargets& targets);
    bool update_use(unsigned ticks, bool use, const UseTargets& targets, CameraPose pose);
    bool update_cell(CameraPose pose);
    void update_periodic(unsigned ticks, CameraPose pose);
    std::optional<CameraPose> take_reposition() { return std::exchange(reposition_, {}); }
    bool use_from_pointer(const UseTargets& targets, CameraPose pose);
    void initialize_script(CameraPose pose);
    std::vector<HudCommand> take_hud_commands() { return std::exchange(hudCommands_, {}); }
    void reveal(unsigned x,unsigned y);
    std::uint64_t exploration_revision() const { return explorationRevision_; }
    bool occupied(std::int64_t x,std::int64_t y) const;
private:
    Level(LevelData data, std::shared_ptr<ScenarioState> session) : LevelData(std::move(data)),
        doors(instances().panels), session_(std::move(session)) {}
    ScriptEffects execute(ScriptEvent event, CameraPose pose, const UseTargets& targets = {});
    std::optional<unsigned> lastCell_;
    std::vector<HudCommand> hudCommands_;
    bool publish(ScriptEffects effects);
    bool interact(const UseTargets&, bool keyboard, CameraPose pose);
    std::optional<unsigned> requestedLevel_;
    std::optional<LevelScript> script_;
    std::shared_ptr<ScenarioState> session_;
    std::optional<CameraPose> reposition_;
    unsigned scriptTicks_{}, useWait_{};
    std::vector<int> occupants_;
    std::vector<std::uint8_t> exploration_;
    std::uint64_t explorationRevision_{};
};
}
