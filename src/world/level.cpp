#include "world/level.h"
#include <algorithm>
#include <cstdlib>
namespace woe {
Level Level::load(RscArchive& archive,unsigned number,std::uint64_t librarySize) {
    Level level(LevelData::load(archive,number,librarySize),number);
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
    const auto stored = script_ && (plane == 3 || plane == 9)
        ? script_->attribute(x, y, plane) : LevelData::attribute(x, y, plane);
    return plane == 9 ? doors.passage(x, y, stored) : stored;
}

bool Level::publish(ScriptEffects effects) {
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
    if (number_ != 0 || requestedLevel_) return false;
    initialize_script();
    if (requestedLevel_) return false;
    useWait_ -= std::min(ticks, useWait_);
    scriptTicks_ += ticks;
    if (scriptTicks_ >= 0x40) {
        publish(script_->run(ScriptEvent::periodic, {}, doors.panels_));
        scriptTicks_ = 0;
    }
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
