#pragma once

#include "geometry/camera.h"
#include <vortex/core/geometry/incremental_line.h>
#include <array>
#include <chrono>
#include <functional>

namespace woe {
// Convert elapsed simulation time to the IRQ count consumed by a DOS update.
// Fractional ticks survive calls; reading elapsed ticks does not advance motion.
class MotionClock {
public:
    std::uint16_t ticks(std::chrono::nanoseconds elapsed);
private:
    std::uint64_t remainder_{};
};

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
    bool right_hand_moves() const { return rightHandMoves_; }
    int scene_row_offset() const { return bobRows_+2; }
    std::array<int,3> speeds() const { return {longitudinal_,strafeSpeed_,turnSpeed_}; }
    void arrive(CameraPose destination) { pose_=destination; }
    // Scripted reposition (6A69h) clears all three movement words.
    void reposition(CameraPose destination) { arrive(destination); longitudinal_=strafeSpeed_=turnSpeed_=0; }
    void stop() { reposition(pose_); forward_={}; lateral_={}; }

    // Each axial step independently checks the leading edge of the player footprint.
    void update(MotionInput input, std::uint16_t ticks, const Level&, const CameraProjection&,
                const std::function<bool(CameraPose)>& continueAfterStep = {});
private:
    struct Stepper {
        int heading=-1;
        bool yFirst{}, axial{};
        vortex::IncrementalLine line;
        void prepare(const CameraProjection&,int angle);
        void advance(CameraPose&,const Level&,bool reverse,unsigned& remaining);
    };
    CameraPose pose_;
    std::uint16_t stridePhase_{}; // GS:98BE, updated after longitudinal decay.
    int longitudinal_{}, strafeSpeed_{}, turnSpeed_{};
    bool rightHandMoves_{};
    int bobRows_=-3;
    unsigned bobPhase_{},bobTicks_{};
    Stepper forward_, lateral_;
};
}
