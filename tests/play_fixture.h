#pragma once

#include "app/play_level.h"
#include <SDL3/SDL_scancode.h>

namespace woe_test {
// Test replays use the initial HUD mode. The application selects its requested mode before attachment.
inline woe::HudSession& attach_hud(woe::PlayLevel& play, woe::PlaySession& session,
                                   const woe::HudResources& resources) {
    auto& hud = play.hud.emplace(resources, session.random, session.player, play.simulation.sonar,
                                 play.assets.archive());
    play.simulation.attach_hud(hud);
    return hud;
}

inline void tap(woe::PlaySimulation& simulation, SDL_Scancode key) {
    simulation.key(key, true);
    simulation.key(key, false);
}
}
