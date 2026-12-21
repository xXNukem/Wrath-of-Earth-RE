#pragma once
#include "resources/level_data.h"
#include "resources/sound.h"
#include "world/projectiles.h"
#include "world/doors.h"
#include <vortex/world/trial.h>
#include "world/level_script.h"

#include <vortex/core/geometry/grid_contact.h>
#include <vortex/core/rational_time.h>
#include <vortex/core/graphics/indexed_light_grid.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace woe {
class ActorCatalog;
class GameRandom;
class CombatLighting;
struct ActorStep;
struct ActorDecision;
// Stored resources remain immutable. Scripts, doors and movement share live world state.
class Level : public LevelData {
public:
    using TerrainContact=vortex::GridContact<64,1024>;
    static constexpr vortex::GridFootprint body_footprint{0x6400,0x6800,51};
    static Level load(RscArchive&,unsigned number,std::uint64_t librarySize, std::shared_ptr<ScenarioState> session = {});
    // The catalog and recipient outlive the level. All calls are synchronous.
    void bind_sounds(const ActorCatalog& actors, SoundSink sink) {
        actorCatalog_ = &actors;
        onSound = std::move(sink);
    }
    SoundSink onSound;
    std::optional<Sound> positional(Sound, unsigned x, unsigned y, CameraPose) const;
    void play_at(Sound, unsigned x, unsigned y, CameraPose) const;
    std::uint16_t door_sound(std::size_t panel, bool closing) const;
    void play_door_closures(CameraPose) const;
    bool timed_actor_sound() const { return soundTicks_ >= 0x100; }
    void apply_trial(const vortex::world::Trial&);
    LevelDoors doors;
    Projectiles projectiles;
    void bind_lighting(std::shared_ptr<const CombatLighting> lighting) { lighting_=std::move(lighting); projectileLight_.clear(); }
    void prepare_lighting() const;
    std::uint64_t ambient_revision() const { return ambientRevision_; }
    std::uint64_t geometry_revision() const { return geometryRevision_; }
    std::uint64_t material_revision() const { return materialRevision_; }
    bool trial_exposure() const { return !exposure_.pixels().empty(); }
    std::uint8_t scene_light(unsigned x,unsigned y) const;
    std::uint8_t ambient_light(unsigned x,unsigned y) const;
    // Delivered synchronously in DOS order. Handlers may update victims; pool and level replacement follow dispatch.
    std::function<void(const AttackHit&)> onAttackHit;
    bool report_hit(const AttackHit&,std::int8_t power,const PlayerHitHandler& hitPlayer);
    bool projectile_hit(const AttackHit&,const Projectile&,CameraPose player,const PlayerHitHandler&);
    std::optional<unsigned> projectile_occupant(std::int64_t x,std::int64_t y,std::optional<unsigned> owner) const;
    auto& ground_objects() { return instances_.ground; }
    const auto& ground_objects() const { return instances_.ground; }
    const auto& panels() const { return doors.panels(); }
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;
    std::optional<unsigned> requested_level() const { return requestedLevel_; }
    // A selected closed door or script action 05h consumes the use.
    bool update_interaction(unsigned ticks, bool use, const UseTargets& targets);
    bool update_use(unsigned ticks, bool use, const UseTargets& targets, CameraPose pose);
    void bind_inventory(Inventory& inventory,const ItemCatalog& catalog) { items_.emplace(ScriptItems{inventory,catalog}); }
    void item_event(ScriptEvent,unsigned id,CameraPose,UseTargets targets = {});
    bool can_talk(unsigned ordinal,CameraPose) const;
    std::optional<unsigned> nearby_speaker(CameraPose) const;
    Interaction preview(ScriptEvent,CameraPose,const UseTargets&);
    bool pickup_hint(CameraPose,const UseTargets&);
    bool update_cell(CameraPose pose);
    std::optional<std::array<unsigned,2>> countdown() const {
        if (!session_->showCountdown) return {};
        return std::array<unsigned,2>{session_->variables[509],session_->variables[510]};
    }
    void place_actor(unsigned ordinal,std::int32_t x,std::int32_t y);
    static constexpr unsigned animation_interval = 60; // IRQ ticks per object cycle.
    void accrue_animation_ticks(std::uint16_t);
    // A session supplies its shared stream. Legacy journals and isolated actor
    // probes omit the cell pass. True signals the common object step at D8DEh.
    bool sample_animations(CameraPose, GameRandom* cellRandom = nullptr);
    bool device_ready(unsigned id) const;
    std::optional<CameraPose> sample_launcher();
    ActorDecision update_actor(unsigned ordinal,const ActorStep&);
    void update_actors(const ActorStep&);
    void alert_actors(CameraPose);
    void advance_countdown(unsigned ticks);
    // The host samples the shared suit/scenario interval. Raw level interaction
    // tests can request the script event separately from player timers.
    void sample_scenario(CameraPose pose, const PlayerHitHandler& damage);
    void update_periodic(unsigned ticks, CameraPose pose);
    const std::vector<TexturePatch>& texture_patches() const;
    std::optional<CameraPose> take_reposition() { return std::exchange(reposition_, {}); }
    bool use_from_pointer(const UseTargets& targets, CameraPose pose);
    void initialize_script(CameraPose pose);
    std::vector<HudCommand> take_hud_commands() { return std::exchange(hudCommands_, {}); }
    void reveal(unsigned x,unsigned y);
    std::uint64_t exploration_revision() const { return explorationRevision_; }
    bool occupied(std::int64_t x,std::int64_t y) const;
private:
    friend class LevelScript;
    const ActorCatalog* actorCatalog_{};
    std::uint16_t soundTicks_{};
    void death_sound(const EntitySpriteInstance&, CameraPose) const;
    void advance_mines(CameraPose);
    bool damage_actor(unsigned ordinal,std::int8_t power,bool playerShot);
    bool step_actor(unsigned ordinal,const ActorStep&);
    bool occupied(std::int64_t x,std::int64_t y,int radius,int vacatedCell) const;
    std::optional<unsigned> find_occupant(std::int64_t x,std::int64_t y,int radius,int vacatedCell,
                                          bool projectile,std::optional<unsigned> owner) const;
    using LevelData::attribute_byte;
    using LevelData::face_material_byte;
    LevelInstances& script_instances() { return instances_; }
    Level(LevelData data, std::shared_ptr<ScenarioState> session) : LevelData(std::move(data)),
        doors(instances().panels), session_(std::move(session)) {}
    ScriptEffects execute(ScriptEvent event, CameraPose pose, const UseTargets& targets = {}, bool environmentSample = false);
    std::optional<unsigned> lastCell_;
    std::vector<HudCommand> hudCommands_;
    bool publish(ScriptEffects effects);
    bool interact(const UseTargets&, bool keyboard, CameraPose pose);
    std::optional<unsigned> requestedLevel_;
    std::optional<LevelScript> script_;
    std::optional<ScriptItems> items_;
    std::shared_ptr<ScenarioState> session_;
    std::optional<CameraPose> reposition_;
    std::uint8_t actorCycleTicks_{};
    unsigned scriptTicks_{};
    vortex::Countdown useWait_;
    std::uint64_t geometryRevision_{}, materialRevision_{}, ambientRevision_{};
    vortex::IndexedLightField exposure_;
    std::shared_ptr<const CombatLighting> lighting_;
    mutable vortex::IndexedLightField projectileLight_;
    std::vector<int> occupants_;
    std::vector<std::uint8_t> exploration_;
    std::uint64_t explorationRevision_{};
};
}
