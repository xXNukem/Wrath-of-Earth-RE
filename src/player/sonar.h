#pragma once
#include "world/camera_pose.h"
#include <bitset>
#include <functional>
#include <optional>

namespace woe {
class Level;
class PlayerState;
class GameRandom;
using SonarCells=std::bitset<128*128>;
class Sonar {
public:
    using Visibility=std::function<const SonarCells&(CameraPose)>;
    void request() { pending_=true; }
    void adjust(int direction) {
        const int next = radius_ - 1 + direction % radiusCount;
        radius_ = 1 + (next + radiusCount) % radiusCount;
    }
    int radius() const { return radius_; }
    void update(Level&,CameraPose,PlayerState&,GameRandom&,const Visibility&);
private:
    static constexpr int radiusCount = 8;
    bool pending_{};
    int radius_=1;
    std::optional<unsigned> lastCell_;
};
}
