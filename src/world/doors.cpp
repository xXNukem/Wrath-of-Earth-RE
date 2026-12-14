#include "world/doors.h"
#include "world/level.h"
#include "resources/sound.h"
#include "world/camera_pose.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
bool door(unsigned flags) {
    const unsigned kind = flags & 15;
    return kind <= 4;
}
}
vortex::OpeningCell panel_cell(const PanelInstance& panel) {
    using Axis=vortex::OpeningAxis;
    const auto& r=panel.raw;
    const auto mode=r[3]&15;
    const vortex::Point offset{mode && mode!=4 ? 32. : 0.,mode==0 ? 32. : 0.};
    const auto axis=r[3]&0x40 ? (r[2] ? Axis::reverseDiagonal : Axis::diagonal)
                              : (r[2] ? Axis::alongY : Axis::alongX);
    return {r[0],r[1],offset,axis};
}

LevelDoors::LevelDoors(const std::vector<PanelInstance>& panels)
    : panels_(panels), groups_(panels.size(),{4,30,0xff}), passageDelta_(128 * 128) {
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
            return vortex::OpeningLink{driven,panels[index].next(),panel_cell(panels[index])};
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
    return groups_.pose(index);
}

vortex::Point LevelDoors::displacement(std::size_t index) const {
    return pose(index).value().offset;
}

bool LevelDoors::permitted(std::size_t index) const {
    return index<panels_.size() && !(panels_[index].raw[3]&0x80);
}

bool LevelDoors::start(std::size_t index,vortex::OpeningOrder order) {
    return groups_.request(index,permitted(index),order,[&](const auto& change) {
        if (change.driven) return;
        auto& phase=panels_[change.leaf].raw[8];
        // 2EBBh increments even a passive attachment shared by several
        // controls in 00A. Automatic opening at 2FB1h resumes its travel.
        if (order == vortex::OpeningOrder::onlyClosed) phase = std::uint8_t(phase+4);
        else phase = (phase&0x3f) ? phase&0x3f : 4;
    });
}

bool LevelDoors::use(std::size_t index) {
    return start(index,vortex::OpeningOrder::onlyClosed);
}

bool LevelDoors::activate_cell(int x,int y) {
    const auto index=groups_.atCell(x,y);
    return index && start(*index,vortex::OpeningOrder::open);
}

bool LevelDoors::request_for_actor(EntitySpriteInstance& actor) {
    if (actor.door_link()) return false;
    const auto cell=actor.contact_cell();
    const auto leaf=groups_.atCell(cell&255,cell>>8);
    if (!leaf) return false;
    // 2F79h stores a byte offset, not the ordinal of the panel.
    const auto head = groups_.at(*leaf).leaves.front();
    if (head > std::numeric_limits<std::uint32_t>::max() / PanelInstance::stride)
        throw std::overflow_error("Door link outside the DOS instance area");
    if (!start(*leaf,vortex::OpeningOrder::open)) {
        actor.raw[18]=(actor.orientation()+4)&7;
        actor.raw[15]&=7;
        return false;
    }
    actor.set_door_link(static_cast<std::uint32_t>(head * PanelInstance::stride));
    actor.set_direction_timer(0x400);
    return true;
}

void LevelDoors::maintain_actor_link(EntitySpriteInstance& actor,bool checkDistance,const Level& level) {
    const auto link=actor.door_link();
    if (!link) return;
    const auto panel = link / PanelInstance::stride;
    if (checkDistance && !groups_.near(panel,actor.cell_x(),actor.cell_y(),1)) {
        actor.set_door_link(0);
        return;
    }
    groups_.request(panel,true,vortex::OpeningOrder::holdOpen,[&](const auto& change) {
        auto& leaf=panels_[change.leaf].raw;
        if (!change.driven) leaf[8]=32;
        if (level.attribute(leaf[0],leaf[1],9)>=0x80)
            passageDelta_[leaf[1]*128+leaf[0]]-=0x30;
    });
}

void LevelDoors::update(std::uint16_t elapsed, int x, int y) {
    groups_.accrue(elapsed);
    sample_phase(x,y);
}

std::uint16_t Level::door_sound(std::size_t panel, bool shutting) const {
    const auto& leaf = panels().at(panel).raw;
    const unsigned mode = (leaf[3] & 6) >> 1;
    constexpr std::array<char,3> opening{'O','L','A'}, closing{'C','M','B'};
    if (mode >= opening.size()) return 0;
    if (number() == 11) return sound_key('I', shutting ? 'B' : 'A');
    return sound_key('D', (shutting ? closing : opening)[mode]);
}

bool LevelDoors::sample_phase(int x,int y) {
    const vortex::OpeningCell player{x,y};
    return groups_.sample([&](int cx,int cy){ return player.near(cx,cy,1); },[&](const auto& change) {
        auto& leaf=panels_[change.leaf].raw;
        if (!change.driven) leaf[8]=change.pose.travel | (change.pose.closing?0x80:0);
        if (change.pose.passable!=change.wasOpen)
            passageDelta_[leaf[1]*128+leaf[0]]+=change.wasOpen ? 0x30 : -0x30;
    });
}

// 1862h scans after actor and projectile updates. A linked actor can
// restore 20h on both leaves in the same pass that DB19h wrote 9Ch.
void Level::play_door_closures(CameraPose player) const {
    if (!onSound) return;
    for (std::size_t i = 0; i < panels().size(); ++i) {
        const auto& leaf = panels()[i].raw;
        if (leaf[7] == 0xff && doors.state(i) == 0x9c)
            play_at({door_sound(i,true),0x14},leaf[0],leaf[1],player);
    }
}

std::uint8_t LevelDoors::passage(int x, int y, std::uint8_t stored) const {
    if (passageDelta_.empty()) return stored;
    if (x < 0 || x >= 128 || y < 0 || y >= 128) throw std::out_of_range("Door passage cell");
    return stored + passageDelta_[y * 128 + x];
}
}
