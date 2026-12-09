#pragma once

#include "geometry/camera.h"
#include <chrono>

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
    int scene_row_offset() const { return bobRows_+2; }
    // 6A69h clears the speeds. Strafe and turn are transient input channels.
    void reposition(CameraPose destination) { pose_=destination; longitudinal_=0; }
    void stop() { longitudinal_=0; forward_={}; lateral_={}; }

    // Each axial step independently checks the leading edge of the player footprint.
    void update(MotionInput input, std::uint16_t ticks, const Level&, const CameraProjection&);
private:
    struct Stepper {
        int heading=-1, major{}, minor{}, error{};
        bool yFirst{};
        void prepare(const CameraProjection&,int angle);
        void advance(CameraPose&,const Level&,bool reverse,unsigned& remaining);
    };
    CameraPose pose_;
    std::uint16_t stridePhase_{}; // GS:98BE, updated after longitudinal decay.
    int longitudinal_{};
    int bobRows_=-3;
    unsigned bobPhase_{},bobTicks_{};
    Stepper forward_, lateral_;
};
}
