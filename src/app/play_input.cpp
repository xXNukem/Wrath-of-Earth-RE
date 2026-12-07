#include "app/play_input.h"
#include <algorithm>
#include <cmath>

namespace woe {
void PlaySimulation::reset(std::uint64_t now) {
    last_=now;
    clock_={};
    pendingTicks_=0;
    mouseRemainder_=0;
    actions_={};
    shiftLeft_=shiftRight_=false;
    player_=PlayerMotion(player_.pose());
}

void PlaySimulation::advance(std::uint64_t now) {
    constexpr unsigned ticksPerUpdate=4;
    while (now>last_) {
        // Keep elapsed counts within the width of the PIT counter.
        const auto elapsed=std::min<std::uint64_t>(now-last_,1000000000);
        last_+=elapsed;
        pendingTicks_+=clock_.ticks(std::chrono::nanoseconds(elapsed));
        while (pendingTicks_>=ticksPerUpdate) {
            actions_.mouseTurn=int(std::trunc(mouseRemainder_));
            mouseRemainder_-=actions_.mouseTurn;
            player_.update(actions_,ticksPerUpdate,level_,camera_);
            pendingTicks_-=ticksPerUpdate;
        }
    }
}

void PlaySimulation::key(SDL_Scancode code,bool down) {
    switch (code) {
        case SDL_SCANCODE_W: actions_.forward=down; break;
        case SDL_SCANCODE_S: actions_.backward=down; break;
        case SDL_SCANCODE_A: actions_.strafeLeft=down; break;
        case SDL_SCANCODE_D: actions_.strafeRight=down; break;
        case SDL_SCANCODE_LEFT: actions_.turnLeft=down; break;
        case SDL_SCANCODE_RIGHT: actions_.turnRight=down; break;
        case SDL_SCANCODE_LSHIFT: shiftLeft_=down; break;
        case SDL_SCANCODE_RSHIFT: shiftRight_=down; break;
        default: return;
    }
    actions_.fast=shiftLeft_ || shiftRight_;
}

void PlaySimulation::mouse(float dx) {
    // Relative device units, independent of logical presentation and viewport.
    mouseRemainder_=std::fmod(mouseRemainder_-dx,4096.0);
}
}
