#pragma once
#include "resources/level_data.h"
#include "world/doors.h"
#include <utility>
namespace woe {
// A decoded immutable level plus the runtime spatial index used by movement.
class Level : public LevelData {
public:
    static Level load(RscArchive&,unsigned number,std::uint64_t librarySize);
    LevelDoors doors;
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;
    bool occupied(std::int64_t x,std::int64_t y) const;
private:
    Level(LevelData data, unsigned number) : LevelData(std::move(data)),
        doors(number == 0 ? LevelDoors(instances().panels) : LevelDoors{}) {}
    std::vector<int> occupants_;
};
}
