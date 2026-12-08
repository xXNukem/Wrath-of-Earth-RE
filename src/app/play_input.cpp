#include "app/play_input.h"
#include "world/level.h"
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <cmath>

namespace woe {
void PlaySimulation::reset(std::uint64_t now) {
    last_=now;
    clock_={};
    pendingTicks_=0;
    mouseRemainder_=0;
    actions_={};
    useHeld_=false;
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
            level_.update_interaction(ticksPerUpdate, useHeld_, targets_);
            if (level_.requested_level()) return;
            player_.update(actions_,ticksPerUpdate,level_,camera_);
            const auto pose = player_.pose();
            level_.doors.update(ticksPerUpdate, pose.x >> 16, pose.y >> 16);
            pendingTicks_-=ticksPerUpdate;
        }
    }
}

void PlaySimulation::key(SDL_Scancode code,bool down) {
    switch (code) {
        case SDL_SCANCODE_SPACE: useHeld_=down; break;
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

void PlaySimulation::relocate(CameraPose pose, std::uint64_t now) {
    reset(now);
    player_ = PlayerMotion(pose);
    targets_ = {};
}

InputResult update_play_input(vortex::input::SDLInput& input, PlaySimulation& simulation, bool& active, bool poseTour) {
    using vortex::input::SDLInput;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        input.handleEvent(event,active);
        if (event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            return InputResult::quit;
        if (event.type==SDL_EVENT_WINDOW_FOCUS_LOST || event.type==SDL_EVENT_WINDOW_FOCUS_GAINED) {
            if (event.window.windowID==input.windowId()) active=false;
            continue;
        }
        if (event.type==SDL_EVENT_KEY_DOWN && event.key.windowID==input.windowId() &&
            event.key.scancode==SDL_SCANCODE_ESCAPE) return InputResult::quit;
        if (!active) continue;
        if ((event.type==SDL_EVENT_KEY_DOWN || event.type==SDL_EVENT_KEY_UP) &&
            event.key.windowID==input.windowId() && !event.key.repeat) {
            simulation.advance(event.key.timestamp);
            if (poseTour && event.type==SDL_EVENT_KEY_DOWN && event.key.scancode==SDL_SCANCODE_F6)
                return InputResult::next_pose;
            simulation.key(event.key.scancode,event.type==SDL_EVENT_KEY_DOWN);
        } else if (event.type==SDL_EVENT_MOUSE_MOTION && event.motion.windowID==input.windowId()) {
            simulation.advance(event.motion.timestamp);
            simulation.mouse(event.motion.xrel);
        }
    }
    const auto captureStatus=input.updateCapture(true);
    if (captureStatus==SDLInput::CaptureStatus::Failed) return InputResult::capture_failed;
    const auto now=SDL_GetTicksNS();
    if (captureStatus==SDLInput::CaptureStatus::Ready) {
        if (!active) simulation.reset(now);
        active=true;
        simulation.advance(now);
    } else {
        active=false;
        simulation.reset(now);
        SDL_Delay(8);
    }
    return InputResult::ready;
}
}
