#include "world/level.h"
#include <cmath>
#include <map>
#include <stdexcept>

namespace woe {
void Level::apply_trial(const vortex::world::Trial& trial) {
    using C=vortex::world::Change;
    if (number()!=trial.ordinal || script_) throw std::invalid_argument("Trial must precede level activation");
    exposure_=trial.exposure;
    auto panels=doors.panels();
    std::map<std::size_t,unsigned> phases;
    for (const auto& change:trial.changes) {
        const auto i=change.id;
        const auto& v=change.values;
        if (change.kind==C::start) continue;
        if (change.kind==C::cell) {
            if (i>=128*128 || change.slot<1 || change.slot>4 || v[0]<0 || v[0]>255 || v[0]!=std::floor(v[0]))
                throw std::invalid_argument("Supported cell channels are A1 to A4");
            auto& field=attribute_byte(i%128,i/128,unsigned(change.slot));
            if (change.slot==4 && (!(field>=1 && field<=3) || v[0]<1 || v[0]>3))
                throw std::invalid_argument("Only an existing wall can change its footprint");
            if (change.slot==3 && attribute(i%128,i/128,4)==1 && v[0]>=64)
                throw std::invalid_argument("Animated appearance must be in the first 64 entries");
            field=std::uint8_t(v[0]);
        } else if (change.kind==C::entity) {
            if (v[0]<0 || v[0]>=128 || v[1]<0 || v[1]>=128 || v[2] ||
                std::floor(v[0])+.5!=v[0] || std::floor(v[1])+.5!=v[1])
                throw std::invalid_argument("Place native objects at cell centers");
            const auto x=std::uint8_t(v[0]),y=std::uint8_t(v[1]);
            if (attribute(x,y,4)) throw std::invalid_argument("Object intersects a wall");
            if (!i) throw std::invalid_argument("Invalid object");
            if (i-1<instances_.cells.size()) {
                auto& obj=instances_.cells.at(i-1);
                obj.raw[0]=x; obj.raw[1]=y;
            } else {
                const auto first=1+instances_.cells.size()+instances_.entities.size();
                if (i<first) throw std::invalid_argument("Actor is bound to the native occupancy grid");
                auto& obj=instances_.ground.at(i-first);
                obj.raw[1]=x; obj.raw[2]=y;
            }
        } else if (change.kind==C::door) {
            const auto pose=doors.pose(i);
            if (!pose || v[0]<0 || v[0]>1 || std::fmod(v[0]*8,1.)!=0 || v[2]>4)
                throw std::invalid_argument("Select a door and an eighth-step phase");
            const auto& leaves=doors.openings().at(i).leaves;
            const auto phase=unsigned(v[0]*32)|(v[2]==3?128u:0u);
            const auto added=phases.emplace(leaves.front(),phase);
            if (!added.second && added.first->second!=phase)
                throw std::invalid_argument("Linked door phases disagree");
            for (auto k:leaves) {
                auto& p=panels.at(k).raw;
                if (!change.slot && k==i) p[3]=std::uint8_t((p[3]&127)|(v[1]?128:0));
                if (added.second && pose->passable!=(v[0]==1)) {
                    auto& passage=attribute_byte(p[0],p[1],9);
                    passage=std::uint8_t(passage+(pose->passable?48:-48));
                }
                p[8]=std::uint8_t(phase);
            }
        } else if (change.kind==C::surface && !v[0] && change.slot<=255) {
            if (doors.pose(i)) throw std::invalid_argument("Cannot replace a sequenced door face");
            auto& p=panels.at(i).raw;
            p[4]=std::uint8_t(change.slot);
            p[5]=0;
        } else throw std::invalid_argument("Use native cell attributes or a fixed panel material");
    }
    doors=LevelDoors(panels);
    ++geometryRevision_;
}
}
