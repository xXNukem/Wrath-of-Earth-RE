#pragma once
#include "app/play_input.h"
#include "app/test_poses.h"
#include <string_view>

namespace woe {
// Isolated DOS probe inputs for manual checks through the normal play loop.
enum class CampaignReplay { none, exit003, alternate003, finale00b, liftModule, mediPack, artifact, cards, weapons, salvo, actorDoor, mentor, suitHit, suitDefeat, explosives };
inline CampaignReplay campaign_replay(std::string_view name) {
    if (name=="003-exit") return CampaignReplay::exit003;
    if (name=="003-alt") return CampaignReplay::alternate003;
    if (name=="00B-final") return CampaignReplay::finale00b;
    if (name=="000-mentor") return CampaignReplay::mentor;
    if (name=="000-actor-door") return CampaignReplay::actorDoor;
    if (name=="000-cards") return CampaignReplay::cards;
    if (name=="002-explosions") return CampaignReplay::explosives;
    if (name=="005-impact") return CampaignReplay::suitHit;
    if (name=="005-defeat") return CampaignReplay::suitDefeat;
    if (name=="005-salvo") return CampaignReplay::salvo;
    if (name=="005-weapons") return CampaignReplay::weapons;
    if (name=="005-module") return CampaignReplay::liftModule;
    if (name=="009-medipack") return CampaignReplay::mediPack;
    if (name=="009-artifact") return CampaignReplay::artifact;
    throw std::invalid_argument("Unknown replay name");
}
inline unsigned replay_level(CampaignReplay replay) {
    switch (replay) {
    case CampaignReplay::mentor: case CampaignReplay::actorDoor: case CampaignReplay::cards: return 0;
    case CampaignReplay::finale00b: return 11;
    case CampaignReplay::explosives: return 2;
    case CampaignReplay::suitHit: case CampaignReplay::suitDefeat:
    case CampaignReplay::salvo: case CampaignReplay::weapons: case CampaignReplay::liftModule: return 5;
    case CampaignReplay::mediPack: case CampaignReplay::artifact: return 9;
    default: return 3;
    }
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
