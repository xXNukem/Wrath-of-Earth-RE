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
    void adjust(int direction) { radius_=1+((radius_-1+direction+8)%8); }
    int radius() const { return radius_; }
    void update(Level&,CameraPose,PlayerState&,GameRandom&,const Visibility&);
private:
    bool pending_{};
    int radius_=1;
    std::optional<unsigned> lastCell_;
};
}
