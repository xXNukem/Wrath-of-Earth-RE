#pragma once
#include "app/play_input.h"
#include "app/test_poses.h"

#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace woe {
// Isolated DOS probe inputs for manual checks through the normal play loop.
enum class CampaignReplay {
    none, exit003, alternate003, finale00b, liftModule, mediPack, artifact, cards,
    weapons, salvo, actorDoor, mentor, suitHit, suitDefeat, explosives
};

namespace replay_detail {
struct Replay {
    std::string_view name;
    CampaignReplay id;
    unsigned level;
};

inline constexpr Replay replays[] = {
    {"000-mentor", CampaignReplay::mentor, 0},
    {"000-actor-door", CampaignReplay::actorDoor, 0},
    {"000-cards", CampaignReplay::cards, 0},
    {"002-explosions", CampaignReplay::explosives, 2},
    {"003-exit", CampaignReplay::exit003, 3},
    {"003-alt", CampaignReplay::alternate003, 3},
    {"00B-final", CampaignReplay::finale00b, 11},
    {"005-impact", CampaignReplay::suitHit, 5},
    {"005-defeat", CampaignReplay::suitDefeat, 5},
    {"005-module", CampaignReplay::liftModule, 5},
    {"005-weapons", CampaignReplay::weapons, 5},
    {"005-salvo", CampaignReplay::salvo, 5},
    {"009-medipack", CampaignReplay::mediPack, 9},
    {"009-artifact", CampaignReplay::artifact, 9},
};
}

inline CampaignReplay campaign_replay(std::string_view name) {
    for (const auto& entry : replay_detail::replays) {
        if (entry.name == name) return entry.id;
    }
    throw std::invalid_argument("Unknown replay name");
}

inline unsigned replay_level(CampaignReplay replay) {
    for (const auto& entry : replay_detail::replays) {
        if (entry.id == replay) return entry.level;
    }
    return 3;
}

inline void prepare_replay(CampaignReplay replay,PlaySession& session,PlaySimulation& sim,
                           Level& level,std::uint64_t now) {
    if (replay==CampaignReplay::none) return;
    if (replay==CampaignReplay::weapons || replay==CampaignReplay::salvo) {
        sim.enable_weapon_replay();
        sim.relocate(replay==CampaignReplay::salvo ? CameraPose{0x88000,0x5a8000,0xb00}
                                               : CameraPose{0x5c8000,0x728000,0x400},now);
    } else if (replay==CampaignReplay::suitHit || replay==CampaignReplay::suitDefeat) {
        if (replay==CampaignReplay::suitDefeat) {
            session.player.health=0x0601;
            session.player.condition(SuitSystem::shield)=0;
            session.player.condition(SuitSystem::bioSupport)=0;
        }
        sim.relocate(test_poses("subducator").front(),now);
    } else if (replay==CampaignReplay::explosives) {
        session.inventory.insert(0x16);
        session.inventory.insert(0x18);
        const auto& head=level.actor(21);
        sim.relocate({(unsigned(head.cell_x())<<16)+0x200,unsigned(head.y()),0},now);
    } else if (replay==CampaignReplay::mentor) {
        session.player.health=0x8000; // 04h can be picked up only with missing health.
        sim.relocate({0x588000,0x0b8000,0x400},now);
    } else if (replay==CampaignReplay::actorDoor) {
        level.place_actor(17,0x128000,0x378000);
        sim.relocate({0x138000,0x3a8000,0xb00},now);
    } else if (replay==CampaignReplay::cards) {
        session.inventory.insert(7);
        session.inventory.insert(8);
        sim.relocate({0x758000,0x498000,0xc00},now);
    } else if (replay==CampaignReplay::liftModule) {
        sim.relocate({0x5c8000,0x728000,0x400},now);
    } else if (replay==CampaignReplay::mediPack) {
        session.player.health=0x4200;
        sim.relocate({0x4b8000,0x188000,0},now);
    } else if (replay==CampaignReplay::artifact) {
        session.player.condition(SuitSystem::shield)=0x4000;
        sim.relocate({0x408000,0x3e8000,0},now);
    } else if (replay==CampaignReplay::finale00b) {
        // Fast-forward destruction of the four targets for this presentation replay. The
        // periodic script still reads each real record after its death dispatch.
        const auto& weapon=session.weapons.catalog[5];
        for (unsigned id=8;id<=11;++id) {
            const auto& target=level.actor(id);
            const AttackHit hit{AttackHitKind::actor,{},id,unsigned(weapon.projectileType&0x7f),
                                unsigned(target.x()),unsigned(target.y())};
            const unsigned shots=(target.vitality()+weapon.power-1)/weapon.power;
            for (unsigned i=0;i<shots;++i) level.report_hit(hit,weapon.power,{});
        }
    } else {
        session.scenario->variables[7]=16;
        if (replay==CampaignReplay::exit003) {
            session.scenario->variables[509]=session.scenario->variables[510]=1;
            sim.relocate({0x88000,0x718000,level.start_pose().heading},now);
        }
    }
}
}
