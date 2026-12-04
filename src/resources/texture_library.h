#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>

namespace woe {
class Level;

struct IndexedTexture {
    std::array<std::uint8_t, 64 * 64> indices;
    std::uint8_t wall(unsigned column, unsigned row) const;
    std::uint8_t plane(std::uint16_t si, std::uint16_t di) const;
};

class TextureLibrary {
public:
    explicit TextureLibrary(const std::filesystem::path& path);
    std::uint64_t size() const { return size_; }
    std::optional<IndexedTexture> read(const Level& level, unsigned slot);

private:
    std::ifstream file_;
    std::uint64_t size_;
};
}
