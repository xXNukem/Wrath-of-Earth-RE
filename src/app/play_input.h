#pragma once
#include "player/player_motion.h"
#include "world/level_script.h"
#include <SDL3/SDL_events.h>
#include <vortex/input/sdl_input.h>

namespace woe {
// SDL timestamps and SDL_GetTicksNS share a time base. Process transitions in
// order so late presentation cannot apply a new key state to earlier steps.
class PlaySimulation {
public:
    PlaySimulation(CameraPose pose,Level& level,const CameraProjection& camera)
        : player_(pose),level_(level),camera_(camera) {}
    void reset(std::uint64_t now);
    void advance(std::uint64_t now);
    void key(SDL_Scancode code,bool down);
    void mouse(float dx);
    void relocate(CameraPose pose, std::uint64_t now);
    void set_door_target(std::optional<std::size_t> door) { targets_ = {door, {}}; }
    void set_use_targets(UseTargets targets) { targets_ = targets; }
    CameraPose pose() const { return player_.pose(); }
private:
    PlayerMotion player_;
    Level& level_;
    const CameraProjection& camera_;
    UseTargets targets_;
    bool useHeld_{};
    MotionClock clock_;
    std::uint64_t last_{};
    unsigned pendingTicks_{};
    MotionInput actions_{};
    bool shiftLeft_{},shiftRight_{};
    double mouseRemainder_{};
};

enum class InputResult { ready, quit, capture_failed, next_pose };
InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation, bool& active,
                              bool poseTour = false);
}
