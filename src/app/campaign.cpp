#include "app/campaign.h"

#include <SDL3/SDL_scancode.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace woe {
Campaign::Campaign(const std::filesystem::path& directory, unsigned difficulty, unsigned number,
                   std::optional<CameraPose> start, unsigned threads, int scale, Helmet* helmet,const vortex::world::Trial* trial)
    : session(directory,std::uint8_t(difficulty)),
      level(directory,number,start,threads,scale,session,helmet ? helmet->shared_bank() : nullptr,trial) {
    journal.difficulty = difficulty;
}

void Campaign::begin_hud(Helmet& helmet, HudMode mode, bool female) {
    journal.female = female;
    auto& hud = level.hud.emplace(helmet.resources(),session.random,session.player,
                                  level.simulation.sonar,level.assets.archive());
    hud.state.female = female;
    hud.select(mode);
    level.simulation.attach_hud(hud,true);
}

void Campaign::published(bool retained, bool hand) {
    if (!retained) level.assets.level.projectiles.presented();
    if (hand && level.hud) level.hud->presented_use_hand();
    if (level.hud) level.hud->campaign.presented();
}

bool Campaign::restore(SaveSlot slot, const std::function<bool(unsigned)>& progress) {
    auto& simulation = level.simulation;
    auto& hud = level.hud.value();
    using Kind = SessionEvent::Kind;

    simulation.replay_legacy_controls();
    simulation.replay_cell_animations(false);
    std::size_t done = 0;
    for (const auto& event : slot.events) {
        if (progress && done % 256 == 0 && !progress(unsigned(done*100/slot.events.size())))
            return false;
        ++done;
        switch (event.kind) {
        case Kind::reset:
        case Kind::resume: simulation.reset(event.time); break;
        case Kind::advance: simulation.advance(event.time); break;
        case Kind::cellAnimations:
            simulation.replay_cell_animations(true);
            break;
        case Kind::controls:
        case Kind::modern:
        case Kind::instruments:
            simulation.replay_controls(event);
            break;
        case Kind::key: simulation.key(static_cast<SDL_Scancode>(event.a),event.b != 0); break;
        case Kind::button: simulation.button(unsigned(event.a)); break;
        case Kind::pointer: {
            float x, y;
            std::memcpy(&x,&event.a,4);
            std::memcpy(&y,&event.b,4);
            if (std::abs(x) > 1000000 || std::abs(y) > 1000000)
                throw std::runtime_error("Invalid pointer motion");
            simulation.pointer(x,y);
            break;
        }
        case Kind::transition:
            if (!simulation.ready_to_load() || level.assets.level.requested_level() != unsigned(event.a))
                throw std::runtime_error("Save transition diverged");
            level.change_level(unsigned(event.a),nullptr,event.time);
            break;
        case Kind::frame: {
            if (simulation.ready_to_load()) throw std::runtime_error("Missing level transition");
            const bool retained = event.a != 0;
            if (!retained) {
                const auto shading = session.player.infrared_active() ? Shading::infrared : Shading::original_static;
                level.scene.prepare_targets(simulation.pose(),shading,simulation.item_animation_ticks());
            }
            const bool visible = hud.page.screen < 0 && !hud.campaign.active() && !simulation.game_result();
            if (visible) {
                simulation.update_sight(level.scene.sight_candidates());
                simulation.prepare_item_readouts(level.scene.use_targets());
                hud.state.contact = level.scene.hud_contact();
            }
            published(retained,event.b != 0);
            simulation.set_use_targets(level.scene.use_targets());
            break;
        }
        }
    }
    if (simulation.modal() || simulation.game_result() || level.assets.level.requested_level() ||
        level.assets.level.number() != slot.level)
        throw std::runtime_error("Save did not end in gameplay");
    simulation.end_replay();
    journal = std::move(slot);
    return true;
}
}
