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
    : panels_(panels), groups_(panels.size()), passageDelta_(128 * 128) {
    for (std::size_t i = 0; i < panels.size(); ++i) {
        const auto& r = panels[i].raw;
        if (!door(r[3]) || r[7] != 0xff) continue;
        const unsigned travel=r[8]&0x3f;
        groups_.addChain(i,{32,travel,travel!=0 && !(r[8]&0x80)},[&](auto index,auto previous) {
            const auto& leaf=panels[index].raw;
            const bool driven=door(leaf[3]);
            if (leaf[0]>=128 || leaf[1]>=128 || (driven && leaf[7]!=previous.value_or(0xff)))
                throw std::runtime_error("Invalid door leaf link");
            // Several heads in 00A end at the same ordinary panel.
            return vortex::OpeningLink{driven,leaf[6]==0xff ? std::nullopt : std::optional<std::size_t>{leaf[6]}};
        });
    }
    for (std::size_t i = 0; i < panels.size(); ++i)
        if (door(panels[i].raw[3]) && !groups_.bound(i))
            throw std::runtime_error("Door leaf has no chain head");
}

std::optional<unsigned> LevelDoors::state(std::size_t index) const {
    const auto sample=pose(index);
    if (!sample) return {};
    return sample->travel | (sample->closing ? 0x80u : 0u);
}

std::optional<vortex::OpeningPose> LevelDoors::pose(std::size_t index) const {
    if (!groups_.bound(index)) return {};
    const auto mode=panels_[index].raw[3]&15;
    const vortex::Point offset{mode && mode!=4 ? 32. : 0.,mode==0 ? 32. : 0.};
    return groups_.at(index).pose(offset);
}

vortex::Point LevelDoors::displacement(std::size_t index) const {
    return pose(index).value().offset;
}

void LevelDoors::start(Group& group) {
    group.request(4,[&](auto i) {
        if (groups_.bound(i)) return;
        auto& phase=panels_[i].raw[8];
        phase=(phase&0x3f) ? phase&0x3f : 4;
    });
}

bool LevelDoors::use(std::size_t index) {
    if (state(index) != 0u) return false;
    if (panels_[index].raw[3] & 0x80) return false;
    start(groups_.at(index));
    return true;
}

std::optional<std::size_t> LevelDoors::at_cell(int x,int y) const {
    return groups_.findLeaf([&](auto i) {
        const auto& leaf=panels_[i].raw;
        return leaf[0]==x && leaf[1]==y;
    });
}

bool LevelDoors::activate_cell(int x,int y) {
    const auto index=at_cell(x,y);
    if (!index || (panels_[*index].raw[3]&0x80)) return false;
    start(groups_.at(*index));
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
    auto& group=groups_.at(*leaf);
    start(group);
    actor.set_door_link(9*group.leaves.front()); // 2F79h, offset in the DOS instance area.
    actor.set_direction_timer(0x400);
    return true;
}

void LevelDoors::maintain_actor_link(EntitySpriteInstance& actor,bool checkDistance,const Level& level) {
    const auto link=actor.door_link();
    if (!link) return;
    auto& group=groups_.at(link/9);
    if (checkDistance && !group.near([&](auto index) {
            const auto& leaf=panels_[index].raw;
            return std::abs(int(leaf[0])-actor.cell_x())<=1 && std::abs(int(leaf[1])-actor.cell_y())<=1;
        })) {
        actor.set_door_link(0);
        return;
    }
    group.hold(32,[&](auto index) {
        auto& leaf=panels_[index].raw;
        if (!groups_.bound(index)) leaf[8]=32;
        if (level.attribute(leaf[0],leaf[1],9)>=0x80)
            passageDelta_[leaf[1]*128+leaf[0]]-=0x30;
    });
}

void LevelDoors::update(std::uint16_t elapsed, int x, int y) {
    ticks_ += static_cast<std::uint8_t>(elapsed);
    sample_phase(x,y);
}

bool LevelDoors::sample_phase(int x,int y) {
    const auto near=[&](auto i) {
        return std::abs(panels_[i].raw[0]-x)<=1 && std::abs(panels_[i].raw[1]-y)<=1;
    };
    return groups_.sample(ticks_,30,4,near,[&](auto i,const auto& motion,bool wasOpen) {
        auto& leaf=panels_[i].raw;
        if (!groups_.bound(i)) leaf[8]=motion.travel() | (motion.closing()?0x80:0);
        if (motion.open()!=wasOpen) passageDelta_[leaf[1]*128+leaf[0]]+=wasOpen ? 0x30 : -0x30;
    });
}

std::uint8_t LevelDoors::passage(int x, int y, std::uint8_t stored) const {
    if (passageDelta_.empty()) return stored;
    if (x < 0 || x >= 128 || y < 0 || y >= 128) throw std::out_of_range("Door passage cell");
    return stored + passageDelta_[y * 128 + x];
}
}
