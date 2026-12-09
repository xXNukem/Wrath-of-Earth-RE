#pragma once
#include "render/hud_state.h"
#include "player/weapon_state.h"
#include "resources/hud_resources.h"
#include "world/level.h"
#include <algorithm>
#include <bitset>
#include <stdexcept>
#include <vortex/core/rational_time.h>

namespace woe {
// 8360h selects the transition for each panel. 90D8h dispatches the open
// panels in ascending order, consuming shared random bytes on damaged frames.
class HudPanelPlayback {
public:
    HudPanelPlayback() { phases_.fill(7); }
    void advance(const HudResources& h,const HudReadouts& state,std::uint64_t elapsed,
                 const Level& level,CameraPose pose,int steps) {
        std::array<std::optional<std::uint16_t>,6> values{};
        if (state.player) {
            if (state.weapons)
                values[0]=state.weapons->charge(state.weapons->catalog[state.weapons->selected()].supply,*state.player);
            values[3]=state.player->condition(SuitSystem::battery);
            values[4]=state.player->condition(SuitSystem::shield);
            values[5]=state.player->health;
        }
        if ((pose.x>>16)<128 && (pose.y>>16)<128) {
            const auto cell=level.attribute(pose.x>>16,pose.y>>16,5);
            values[1]=(cell&0xf0)<<8;
            values[2]=(cell&15)<<12;
        }
        for (unsigned i=0;i<values.size();++i) {
            if (state.controller()==InstrumentStatus::offline) values[i]=0;
            gauges_.set(i,values[i].has_value());
            if (values[i]) {
                const int target=1+(*values[i]>>11);
                heights_[i]+=std::clamp(target-heights_[i],-steps,steps);
            }
        }
        if (!elapsed && mode_==state.mode) return;
        if (mode_!=state.mode) {
            for (unsigned i=0;i<phases_.size();++i)
                phases_[i]=(h.panels[i].mode==unsigned(state.mode)?h.panelOpen:h.panelClose).at(phases_[i]);
            mode_=state.mode;
        }
        if (interval_.advance(elapsed,20))
            for (auto& phase:phases_) phase=h.panelNext.at(phase);
        visible_.reset();
        if (state.compact || state.controller()==InstrumentStatus::offline) return;
        if (state.controller()==InstrumentStatus::impaired && !state.randomByte)
            throw std::logic_error("Damaged HUD requires the game random stream");
        for (unsigned id=1;id<phases_.size();++id) {
            if (phases_[id]>=7) continue;
            if (state.controller()==InstrumentStatus::impaired && state.randomByte()<28) continue;
            visible_.set(id);
            if (id!=2 || phases_[id]) continue;
            if (state.controller()==InstrumentStatus::healthy) drift_=0;
            else {
                const auto v=state.randomByte();
                drift_=(drift_+(v>0 && v<128)-(v>=128))&127;
            }
        }
    }
    int height(unsigned i) const { return gauges_[i] ? heights_[i] : 0; }
    bool shown(unsigned id) const { return visible_[id]; }
    bool open(unsigned id) const { return shown(id) && !phases_[id]; }
    unsigned phase(unsigned id) const { return phases_[id]; }
    unsigned drift() const { return drift_; }
private:
    std::array<int,6> heights_{1,1,2,1,1,1};
    std::bitset<6> gauges_;
    std::array<unsigned,65> phases_;
    std::bitset<65> visible_;
    std::optional<HudMode> mode_;
    vortex::SampleInterval interval_;
    unsigned drift_{};
};
}
