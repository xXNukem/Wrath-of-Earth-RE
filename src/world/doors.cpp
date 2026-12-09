#include "world/doors.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace woe {
namespace {
bool door(unsigned flags) {
    const unsigned kind = flags & 15;
    return kind == 0 || kind == 2;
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
            if (groupIndex_[index] >= 0 || leaf[7] != previous || !door(leaf[3]) ||
                leaf[0] >= 128 || leaf[1] >= 128)
                throw std::runtime_error("Invalid door leaf chain");
            groupIndex_[index] = group;
            groups_.back().leaves.push_back(index);
            if (leaf[6] == 0xff) break;
            // Some door links lead into a different kind of scripted panel (00A).
            // Its record stays available to the interpreter and has its own phase.
            if (!door(panels.at(leaf[6]).raw[3])) break;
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
    return groups_.at(groupIndex_.at(index)).motion.displacement((panels_[index].raw[3] & 15) == 0
        ? vortex::Point{0,32} : vortex::Point{32,0});
}

void LevelDoors::start(Group& group) {
    group.motion.aim(true);
    if (!group.motion.travel()) group.motion.advance(4);
}

bool LevelDoors::use(std::size_t index) {
    if (state(index) != 0u) return false;
    if (panels_[index].raw[3] & 0x80) return false;
    start(groups_[groupIndex_[index]]);
    return true;
}

bool LevelDoors::activate_cell(int x, int y) {
    for (std::size_t i = 0; i < panels_.size(); ++i) {
        const auto& leaf = panels_[i].raw;
        if (groupIndex_[i] < 0 || leaf[0] != x || leaf[1] != y) continue;
        if (leaf[3] & 0x80) return false;
        start(groups_[groupIndex_[i]]); // A cell request also clears the closing bit.
        return true;
    }
    return false;
}

void LevelDoors::update(std::uint16_t elapsed, int x, int y) {
    ticks_ += static_cast<std::uint8_t>(elapsed);
    if (ticks_ < 30) return;
    ticks_ = 0;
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
        if (m.open() == wasOpen) continue;
        for (auto i : group.leaves) {
            const auto& leaf = panels_[i].raw;
            passageDelta_[leaf[1] * 128 + leaf[0]] += wasOpen ? 0x30 : -0x30;
        }
    }
}

std::uint8_t LevelDoors::passage(int x, int y, std::uint8_t stored) const {
    if (passageDelta_.empty()) return stored;
    if (x < 0 || x >= 128 || y < 0 || y >= 128) throw std::out_of_range("Door passage cell");
    return stored + passageDelta_[y * 128 + x];
}
}
