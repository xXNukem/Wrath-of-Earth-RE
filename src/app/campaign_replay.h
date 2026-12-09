#pragma once
#include "app/play_input.h"
#include <string_view>

namespace woe {
// Isolated DOS probe inputs. All three paths still dispatch the original level events.
enum class CampaignReplay { none, exit003, alternate003, finale00b };
inline CampaignReplay campaign_replay(std::string_view name) {
    if (name=="003-exit") return CampaignReplay::exit003;
    if (name=="003-alt") return CampaignReplay::alternate003;
    if (name=="00B-final") return CampaignReplay::finale00b;
    throw std::invalid_argument("Expected 003-exit, 003-alt or 00B-final");
}
inline unsigned replay_level(CampaignReplay replay) { return replay==CampaignReplay::finale00b ? 11 : 3; }
inline void prepare_replay(CampaignReplay replay,PlaySession& session,PlaySimulation& sim,
                           const Level& level,std::uint64_t now) {
    if (replay==CampaignReplay::none) return;
    if (replay==CampaignReplay::finale00b) {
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
