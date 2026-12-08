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
};

class PlayerMotion {
public:
    explicit PlayerMotion(CameraPose start) : pose_(start) {}
    CameraPose pose() const { return pose_; }
    int longitudinal_speed() const { return longitudinal_; }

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
    int longitudinal_{};
    Stepper forward_, lateral_;
};
}
