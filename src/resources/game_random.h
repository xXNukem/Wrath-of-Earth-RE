#pragma once
#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
// Each original table has a session-wide cursor. Advance before sampling.
enum class RandomTable { gameplay, actorHeading };
class GameRandom {
public:
    explicit GameRandom(const std::filesystem::path& archive, RandomTable source=RandomTable::gameplay);
    GameRandom(std::array<std::uint8_t,1024> table, unsigned seed) : table_(table), index_(seed) {}
    unsigned position() const { return index_; }
    std::uint8_t next() {
        index_=(index_+1)&1023;
        return table_[index_];
    }
private:
    std::array<std::uint8_t,1024> table_;
    unsigned index_;
};
}
