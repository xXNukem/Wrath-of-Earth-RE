#pragma once
#include "app/play_input.h"
#include <string_view>

namespace woe {
// Isolated DOS probe inputs for manual checks through the normal play loop.
enum class CampaignReplay { none, exit003, alternate003, finale00b, liftModule, mediPack, artifact, cards, weapons, salvo, actorDoor };
inline CampaignReplay campaign_replay(std::string_view name) {
    if (name=="003-exit") return CampaignReplay::exit003;
    if (name=="003-alt") return CampaignReplay::alternate003;
    if (name=="00B-final") return CampaignReplay::finale00b;
    if (name=="000-actor-door") return CampaignReplay::actorDoor;
    if (name=="000-cards") return CampaignReplay::cards;
    if (name=="005-salvo") return CampaignReplay::salvo;
    if (name=="005-weapons") return CampaignReplay::weapons;
    if (name=="005-module") return CampaignReplay::liftModule;
    if (name=="009-medipack") return CampaignReplay::mediPack;
    if (name=="009-artifact") return CampaignReplay::artifact;
    throw std::invalid_argument("Unknown replay name");
}
inline unsigned replay_level(CampaignReplay replay) {
    switch (replay) {
    case CampaignReplay::actorDoor: case CampaignReplay::cards: return 0;
    case CampaignReplay::finale00b: return 11;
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
        session.scenario->entityDispatch=[](const LevelData& data,unsigned id) -> unsigned {
            const auto stored=data.instances().entities.at(id).dispatch();
            return data.number()==11 && id>=8 && id<=11 ? (stored&0xf8)|5 : stored;
        };
    } else {
        session.scenario->variables[7]=16;
        if (replay==CampaignReplay::exit003) {
            session.scenario->variables[509]=session.scenario->variables[510]=1;
            sim.relocate({0x88000,0x718000,level.start_pose().heading},now);
        }
    }
}
}
