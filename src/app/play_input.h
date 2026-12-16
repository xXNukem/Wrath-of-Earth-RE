#pragma once
#include "app/bindings.h"
#include "app/hud_session.h"
#include "app/save_slot.h"
#include "player/inventory.h"
#include "player/player_motion.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "resources/actor_catalog.h"
#include "resources/combat_lighting.h"
#include "resources/game_random.h"
#include "resources/sound.h"
#include "world/level.h"

#include <SDL3/SDL_events.h>
#include <vortex/input/pointer.h>
#include <vortex/input/sdl_input.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace woe {
// Session state survives level changes, focus changes and HUD presentation.
struct PlaySession {
    explicit PlaySession(const std::filesystem::path& directory, std::uint8_t difficulty = 1)
        : lighting(std::make_shared<CombatLighting>(directory)), player(directory / "WOE.EXE", difficulty),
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
    // The session owns the journal. During reconstruction no recorder is installed.
    void record(SaveSlot& slot, std::uint64_t now);
    void reset(std::uint64_t now);
    void replay_legacy_controls() { legacyReplay_ = true; }
    void replay_cell_animations(bool enabled) { cellAnimations_ = enabled; }
    void replay_controls(const SessionEvent& event);
    void end_replay();
    void controls(bool modern, bool interacting, bool pinned = false);
    bool pinned() const { return interacting_ && pinned_; }
    HudMode mode() const { return hud_ ? hud_->state.mode : HudMode::search; }
    std::function<UseTargets()> refreshTargets;
    Interaction interaction(const UseTargets& targets);
    void prepare_shortcuts(const Bindings* bindings);
    bool cursor_active() const { return interacting_; }
    bool camera_active() const { return modern_ && !interacting_; }
    void advance(std::uint64_t now);
    bool advance_demo(std::uint16_t ticks) { return !result_ && !ready_to_load() && update(ticks); }
    void demo_trigger(bool held) { keys_.update(SDL_SCANCODE_LCTRL,held,false); }
    void key(SDL_Scancode code,bool down);
    void mouse(float dx);
    void enable_weapon_replay();
    void update_sight(const std::vector<SightCandidate>&);
    void pointer(float dx,float dy);
    void button(unsigned event);
    // HUD and simulation borrow each other until the end of the play session.
    void attach_hud(HudSession&, bool levelFades = false);
    void attach_audio(SoundSink, MusicSink music = {});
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
    // Display only. Authoritative queries and replay always use pose().
    CameraPose visual_pose() const;
    CameraPose pose() const { return player_.pose(); }
private:
    SaveSlot* journal_{};
    enum class Rules { current, preContext, unrestricted };
    Rules rules_ = Rules::current;
    bool cellAnimations_ = true;
    bool modern_{}, interacting_{}, pinned_{}, legacyReplay_{};
    bool contextual() const { return modern_ && rules_ != Rules::preContext; }
    void set_controls(bool modern, bool interacting, bool pinned, Rules rules);
    void interact();
    void release_navigation();
    void clear_controls();
    void record_context();
    std::uint64_t epoch_{}, offset_{}, last_{};
    void log_time(SessionEvent::Kind, std::uint64_t now, int level = 0);
    MusicSink music_;
    bool volumeKey_{};
    HudSession* hud_{};
    bool levelFades_{};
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
    void talk(std::optional<unsigned> speaker = {});
    void drop_selected(unsigned deviceCounter=0);
    void use_selected();
    std::vector<GroundObject>::iterator ground_candidate(bool manual = false);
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
    std::optional<CameraPose> previousView_;
    bool update(std::uint16_t ticks);
    void update_actors_and_scripts(std::uint16_t ticks);
    bool update_environment(std::uint16_t ticks);
    std::uint64_t elapsedTicks_{},itemAnimationTicks_{};
    vortex::input::RelativeAxis turn_{4096};
};

enum class InputResult { ready, quit, capture_failed, next_pose, menu, pause };
// A null profile keeps the direct diagnostic controls, including Escape to quit.
// Invalidate the input context before resuming from a menu or pause.
InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation,
                              bool poseTour = false, float scaleX = 1, float scaleY = 1,
                              const Bindings* bindings = nullptr, float sensitivity = 1,
                              bool* showProfile = nullptr);
}
