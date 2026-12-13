#pragma once

#include "geometry/camera.h"

#include <vortex/core/rational_time.h>
#include <vortex/world/player_motion.h>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

namespace woe {
// Hardware divider and wrapping width of the IRQ count consumed by DOS.
using MotionClock=vortex::StepClock<std::uint16_t,1193182,4659>;

struct MotionInput {
    bool forward{}, backward{}, turnLeft{}, turnRight{}, strafe{}, fast{}, strafeLeft{}, strafeRight{};
    int mouseTurn{};
    // Signed channel words assigned by DOS visor mouse regions at 2393h–2427h.
    std::optional<int> visorSpeed, visorStrafe, visorTurn;
};

class PlayerMotion {
public:
    explicit PlayerMotion(CameraPose start) : pose_(start) {}
    CameraPose pose() const { return pose_; }
    int longitudinal_speed() const { return longitudinal_; }

    std::uint16_t stride_phase() const { return stridePhase_; }
    bool right_hand_moves() const { return motion_.alternate(); }
    int scene_row_offset() const { return motion_.offset()+2; }
    std::array<int,3> speeds() const { return {longitudinal_,strafeSpeed_,turnSpeed_}; }
    void arrive(CameraPose destination) { pose_=destination; }
    // Scripted reposition (6A69h) clears all three movement words.
    void reposition(CameraPose destination) { arrive(destination); longitudinal_=strafeSpeed_=turnSpeed_=0; }
    void stop() { reposition(pose_); motion_.resetDirections(); }

    // Each axial step independently checks the leading edge of the player footprint.
    void update(MotionInput input, std::uint16_t ticks, const Level&, const CameraProjection&,
                const std::function<bool(CameraPose)>& continueAfterStep = {});
private:
    CameraPose pose_;
    std::uint16_t stridePhase_{}; // GS:98BE, updated after longitudinal decay.
    int longitudinal_{}, strafeSpeed_{}, turnSpeed_{};
    vortex::ChannelMotion motion_{-3};
};
}
