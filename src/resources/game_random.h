#pragma once
#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
// WOE.EXE 2D44h. All consumers in a game share this cursor.
class GameRandom {
public:
    explicit GameRandom(const std::filesystem::path& archive);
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
