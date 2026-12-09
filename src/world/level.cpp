#include "world/level.h"
#include <algorithm>
#include <cstdlib>
namespace woe {
Level Level::load(RscArchive& archive,unsigned number,std::uint64_t librarySize) {
    Level level(LevelData::load(archive,number,librarySize),number);
    level.exploration_.resize(128*128);
    for (unsigned y=0;y<128;++y) for (unsigned x=0;x<128;++x)
        level.exploration_[128*y+x]=level.LevelData::attribute(x,y,6);
    level.occupants_.assign(128 * 128, -1);
    for (std::size_t i = 0; i < level.instances().entities.size(); ++i) {
        const auto& record = level.instances().entities[i];
        const unsigned x = record.cell_x(), y = record.cell_y();
        if ((record.dispatch() & 7) < 4 && x < 128 && y < 128)
            level.occupants_[y * 128 + x] = static_cast<int>(i);
    }
    return level;
}

std::uint8_t Level::attribute(unsigned x, unsigned y, unsigned plane) const {
    if (plane==6 && x<128 && y<128) return exploration_[128*y+x];
    const auto stored = script_ && (plane == 3 || plane == 9)
        ? script_->attribute(x, y, plane) : LevelData::attribute(x, y, plane);
    return plane == 9 ? doors.passage(x, y, stored) : stored;
}

void Level::reveal(unsigned x,unsigned y) {
    auto& cell=exploration_.at(128*y+x);
    const auto mapped=std::uint8_t((cell&1) | ((attribute(x,y,4)+1)<<1));
    if (mapped!=cell) { cell=mapped; ++explorationRevision_; }
}

bool Level::publish(ScriptEffects effects) {
    if (effects.reposition) reposition_=effects.reposition;
    if (effects.nextLevel) requestedLevel_ = number_ + 1;
    for (auto& command:effects.hud) hudCommands_.push_back(std::move(command));
    return effects.handledUse;
}

void Level::initialize_script() {
    if (number_!=0 || script_) return;
    LevelScript script(*this);
    publish(script.run(ScriptEvent::initialize, {}, doors.panels_));
    script_.emplace(std::move(script));
}

bool Level::update_interaction(unsigned ticks, bool use, const UseTargets& targets) {
    update_periodic(ticks);
    return update_use(ticks,use,targets);
}

void Level::update_periodic(unsigned ticks) {
    if (number_ != 0 || requestedLevel_) return;
    initialize_script();
    scriptTicks_ += ticks;
    if (!requestedLevel_ && scriptTicks_ >= 0x40) {
        publish(script_->run(ScriptEvent::periodic, {}, doors.panels_));
        scriptTicks_ = 0;
    }
}

bool Level::update_use(unsigned ticks, bool use, const UseTargets& targets) {
    if (number_ != 0 || requestedLevel_) return false;
    initialize_script();
    useWait_ -= std::min(ticks,useWait_);
    return use && !requestedLevel_ && interact(targets,true);
}
bool Level::use_from_pointer(const UseTargets& targets) {
    initialize_script();
    return script_ && !requestedLevel_ && interact(targets,false);
}
bool Level::interact(const UseTargets& targets,bool keyboard) {
    if (targets.door && doors.state(*targets.door) == 0u) {
        doors.use(*targets.door); // A closed locked leaf consumes the same key as an opening leaf.
        return true;
    }
    if (keyboard && useWait_) return false;
    auto effects = script_->run(ScriptEvent::use, targets.wall, doors.panels_);
    if (keyboard) useWait_ = 0x100;
    return publish(std::move(effects));
}

bool Level::occupied(std::int64_t x, std::int64_t y) const {
    constexpr int extent = 128 << 16;
    if (x < 0 || y < 0 || x >= extent || y >= extent) return false;
    const int cx = static_cast<int>(x >> 16), cy = static_cast<int>(y >> 16);
    for (int row = std::max(0, cy - 1); row <= std::min(127, cy + 1); ++row) {
        for (int col = std::max(0, cx - 1); col <= std::min(127, cx + 1); ++col) {
            const int index = occupants_[row * 128 + col];
            if (index < 0) continue;
            const auto& entity = instances().entities[index];
            constexpr int radius = 0x6800;
            if (std::abs(x - entity.x()) <= radius && std::abs(y - entity.y()) <= radius)
                return true;
        }
    }
    return false;
}

}
