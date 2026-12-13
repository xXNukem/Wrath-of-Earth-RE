#pragma once
#include <vortex/core/math/random.h>
#include <cstdint>
#include <filesystem>

namespace woe {
// Each original table has a session-wide cursor. Advance before sampling.
enum class RandomTable { gameplay, actorHeading };
class GameRandom : public vortex::math::ByteCycle<1024> {
public:
    using ByteCycle::ByteCycle;
    explicit GameRandom(const std::filesystem::path& archive,RandomTable source=RandomTable::gameplay);
};
}
