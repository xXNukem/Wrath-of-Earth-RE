#pragma once
#include "resources/level_data.h"
#include <utility>
namespace woe {
// A decoded immutable level plus the runtime spatial index used by movement.
class Level : public LevelData {
public:
    static Level load(RscArchive&,unsigned number,std::uint64_t librarySize);
    bool occupied(std::int64_t x,std::int64_t y) const;
private:
    explicit Level(LevelData data):LevelData(std::move(data)) {}
    std::vector<int> occupants_;
};
}
