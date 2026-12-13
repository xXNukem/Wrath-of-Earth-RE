#pragma once
#include "app/hud_session.h"
#include "player/inventory.h"
#include "player/player_motion.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "resources/actor_catalog.h"
#include "resources/combat_lighting.h"
#include "resources/game_random.h"
#include "world/level.h"

#include <SDL3/SDL_events.h>
#include <vortex/input/pointer.h>
#include <vortex/input/sdl_input.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace woe {
// Session state survives level changes, focus changes and HUD presentation.
struct PlaySession {
    explicit PlaySession(const std::filesystem::path& directory)
        : lighting(std::make_shared<CombatLighting>(directory)), player(directory / "WOE.EXE"),
          weapons(directory / "WOE.EXE"), random(directory / "WOE.RSC"),
          actorHeadingRandom(directory / "WOE.RSC", RandomTable::actorHeading) {}
    std::shared_ptr<CombatLighting> lighting;
    PlayerState player;
    Inventory inventory;
    WeaponState weapons;
    GameRandom random;
    GameRandom actorHeadingRandom;
    std::shared_ptr<ScenarioState> scenario = std::make_shared<ScenarioState>();
};

// SDL timestamps and SDL_GetTicksNS share a time base. Process transitions in
// order so late presentation cannot apply a new key state to earlier steps.
class PlaySimulation {
public:
    PlaySimulation(CameraPose pose, Level& level, const CameraProjection& camera, PlaySession& session,
                   const ItemCatalog& items, const ActorCatalog& actors)
        : items_(items), actors_(actors), player_(pose), level_(level), camera_(camera), session_(session) {
        bind_session();
    }
    void reset(std::uint64_t now);
    void advance(std::uint64_t now);
    void key(SDL_Scancode code,bool down);
    void mouse(float dx);
    void enable_weapon_replay();
    void update_sight(const std::vector<SightCandidate>&);
    void pointer(float dx,float dy);
    void button(unsigned event);
    // HUD and simulation borrow each other until the end of the play session.
    void attach_hud(HudSession&);
    void prepare_item_readouts(const UseTargets&);
    bool modal() const { return hud_ && hud_->modal(); }
    // Publish outgoing presentation before the application replaces the current level.
    bool ready_to_load();
    std::optional<unsigned> game_result() const { return result_; }
    void enter_level(std::uint64_t now);
    const PlayerMotion& movement() const { return player_; }
    void relocate(CameraPose pose, std::uint64_t now);
    Sonar sonar;
    Sonar::Visibility sonarVisibility;
    void set_door_target(std::optional<std::size_t> door) {
        targets_ = {};
        targets_.door = door;
    }
    void set_use_targets(UseTargets targets) { targets_ = std::move(targets); }
    int scene_row_offset() const { return player_.scene_row_offset(); }
    std::uint16_t stride_phase() const { return player_.stride_phase(); }
    std::uint64_t item_animation_ticks() const { return itemAnimationTicks_; }
    std::uint64_t elapsed_ticks() const { return elapsedTicks_; }
    CameraPose pose() const { return player_.pose(); }
private:
    HudSession* hud_{};
    bool transitionStarted_{}, weaponReplay_{};
    bool infraredRelease_{};
    unsigned infraredRepeat_{};
    void sample_infrared();
    std::optional<unsigned> result_;
    void submit(std::vector<HudCommand>);
    void finish(unsigned result);
    vortex::input::ModalKeyboard keys_{true};
    void bind_session();
    void map_keys();
    bool hud_key(SDL_Scancode code);
    bool map_key(SDL_Scancode code);
    bool apply_reposition();
    MotionInput motion(int mouseTurn) const;
    void pickup();
    void talk();
    void drop_selected(unsigned deviceCounter=0);
    void use_selected();
    std::vector<GroundObject>::iterator ground_candidate();
    void collect_automatic();
    void pickup_message(unsigned id, unsigned duration);
    const ItemCatalog& items_;
    const ActorCatalog& actors_;
    PlayerMotion player_;
    Level& level_;
    const CameraProjection& camera_;
    PlaySession& session_;
    UseTargets targets_;
    void fire();
    WeaponSight sight_;
    vortex::SampleInterval sightInterval_;
    std::uint64_t lastSightTick_{};
    MotionClock clock_;
    bool update(std::uint16_t ticks);
    void update_actors_and_scripts(std::uint16_t ticks);
    bool update_environment(std::uint16_t ticks);
    std::uint64_t elapsedTicks_{},itemAnimationTicks_{};
    vortex::input::RelativeAxis turn_{4096};
};

enum class InputResult { ready, quit, capture_failed, next_pose };
InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation,
                              bool poseTour = false, float scaleX = 1, float scaleY = 1);
}
