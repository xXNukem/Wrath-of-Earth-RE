#include "world/doors.h"
#include "world/level.h"
#include <algorithm>
#include <cstdlib>
#include <vortex/core/rational_time.h>
#include <stdexcept>

namespace woe {
namespace {
bool door(unsigned flags) {
    const unsigned kind = flags & 15;
    return kind <= 4;
}
}
LevelDoors::LevelDoors(const std::vector<PanelInstance>& panels)
    : panels_(panels), groupIndex_(panels.size(), -1), passageDelta_(128 * 128) {
    for (std::size_t i = 0; i < panels.size(); ++i) {
        const auto& r = panels[i].raw;
        if (!door(r[3]) || r[7] != 0xff) continue;
        const int group = static_cast<int>(groups_.size());
        const unsigned travel = r[8] & 0x3f;
        groups_.push_back({{32, travel, travel != 0 && !(r[8] & 0x80)}, {}});
        std::size_t previous = 0xff;
        for (auto index = i; ; ) {
            const auto& leaf = panels.at(index).raw;
            if (leaf[0]>=128 || leaf[1]>=128 || groups_.back().leaves.size()>=panels.size())
                throw std::runtime_error("Invalid door leaf chain");
            if (door(leaf[3])) {
                if (groupIndex_[index]>=0 || leaf[7]!=previous)
                    throw std::runtime_error("Invalid door leaf link");
                groupIndex_[index]=group;
            }
            // In 00A several heads end at the same ordinary panel. It receives
            // the chain's phase and A9 writes without becoming an activatable door.
            groups_.back().leaves.push_back(index);
            if (leaf[6]==0xff) break;
            previous = index;
            index = leaf[6];
        }
    }
    for (std::size_t i = 0; i < panels.size(); ++i)
        if (door(panels[i].raw[3]) && groupIndex_[i] < 0)
            throw std::runtime_error("Door leaf has no chain head");
}

std::optional<unsigned> LevelDoors::state(std::size_t index) const {
    if (index >= groupIndex_.size()) return {};
    const int group = groupIndex_[index];
    if (group < 0) return {};
    const auto& m = groups_[group].motion;
    return m.travel() | (m.closing() ? 0x80u : 0u);
}

vortex::Point LevelDoors::displacement(std::size_t index) const {
    if ((panels_.at(index).raw[3]&15)==4) return {0,0};
    return groups_.at(groupIndex_.at(index)).motion.displacement((panels_[index].raw[3] & 15) == 0
        ? vortex::Point{0,32} : vortex::Point{32,0});
}

void LevelDoors::start(Group& group) {
    group.motion.aim(true);
    if (!group.motion.travel()) group.motion.advance(4);
    for (auto i:group.leaves) if (groupIndex_[i]<0) {
        auto& phase=panels_[i].raw[8];
        phase=(phase&0x3f) ? phase&0x3f : 4;
    }
}

bool LevelDoors::use(std::size_t index) {
    if (state(index) != 0u) return false;
    if (panels_[index].raw[3] & 0x80) return false;
    start(groups_[groupIndex_[index]]);
    return true;
}

std::optional<std::size_t> LevelDoors::at_cell(int x,int y) const {
    for (std::size_t i=0;i<panels_.size();++i) {
        const auto& leaf=panels_[i].raw;
        if (groupIndex_[i]>=0 && leaf[0]==x && leaf[1]==y) return i;
    }
    return {};
}

bool LevelDoors::activate_cell(int x,int y) {
    const auto index=at_cell(x,y);
    if (!index || (panels_[*index].raw[3]&0x80)) return false;
    start(groups_[groupIndex_[*index]]);
    return true;
}

bool LevelDoors::request_for_actor(EntitySpriteInstance& actor) {
    if (actor.door_link()) return false;
    const auto cell=actor.contact_cell();
    const auto leaf=at_cell(cell&255,cell>>8);
    if (!leaf) return false;
    if (panels_[*leaf].raw[3]&0x80) {
        actor.raw[18]=(actor.orientation()+4)&7;
        actor.raw[15]&=7;
        return false;
    }
    auto& group=groups_[groupIndex_[*leaf]];
    start(group);
    actor.set_door_link(9*group.leaves.front()); // 2F79h, offset in the DOS instance area.
    actor.set_direction_timer(0x400);
    return true;
}

void LevelDoors::maintain_actor_link(EntitySpriteInstance& actor,bool checkDistance,const Level& level) {
    const auto link=actor.door_link();
    if (!link) return;
    auto& group=groups_.at(groupIndex_.at(link/9));
    if (checkDistance && std::none_of(group.leaves.begin(),group.leaves.end(),[&](auto index) {
            const auto& leaf=panels_[index].raw;
            return std::abs(int(leaf[0])-actor.cell_x())<=1 && std::abs(int(leaf[1])-actor.cell_y())<=1;
        })) {
        actor.set_door_link(0);
        return;
    }
    group.motion.aim(true);
    group.motion.advance(32);
    for (auto index:group.leaves) {
        auto& leaf=panels_[index].raw;
        if (groupIndex_[index]<0) leaf[8]=32;
        if (level.attribute(leaf[0],leaf[1],9)>=0x80)
            passageDelta_[leaf[1]*128+leaf[0]]-=0x30;
    }
}

void LevelDoors::update(std::uint16_t elapsed, int x, int y) {
    ticks_ += static_cast<std::uint8_t>(elapsed);
    sample_phase(x,y);
}

bool LevelDoors::sample_phase(int x,int y) {
    if (!vortex::consumeSampleInterval(ticks_,30)) return false;
    for (auto& group : groups_) {
        auto& m = group.motion;
        if (!m.travel()) continue;
        const bool wasOpen = m.open();
        if (wasOpen) {
            const auto near = [&](std::size_t i) {
                return std::abs(panels_[i].raw[0] - x) <= 1 && std::abs(panels_[i].raw[1] - y) <= 1;
            };
            if (std::any_of(group.leaves.begin(), group.leaves.end(), near)) continue;
            m.aim(false);
        }
        m.advance(4);
        for (auto i : group.leaves) {
            auto& leaf=panels_[i].raw;
            if (groupIndex_[i]<0) leaf[8]=m.travel() | (m.closing()?0x80:0);
            if (m.open()!=wasOpen) passageDelta_[leaf[1] * 128 + leaf[0]] += wasOpen ? 0x30 : -0x30;
        }
    }
    return true;
}

std::uint8_t LevelDoors::passage(int x, int y, std::uint8_t stored) const {
    if (passageDelta_.empty()) return stored;
    if (x < 0 || x >= 128 || y < 0 || y >= 128) throw std::out_of_range("Door passage cell");
    return stored + passageDelta_[y * 128 + x];
}
}
