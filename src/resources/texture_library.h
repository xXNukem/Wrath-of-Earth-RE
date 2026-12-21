#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>

namespace woe {

struct IndexedTexture {
    std::array<std::uint8_t, 64 * 64> indices;
    std::vector<std::uint8_t> emission{};
    const std::uint8_t* mask() const { return emission.empty() ? nullptr : emission.data(); }
    std::uint8_t wall(unsigned column, unsigned row) const;
    std::uint8_t plane(std::uint16_t si, std::uint16_t di) const;
};

using TextureSlots = std::vector<std::optional<IndexedTexture>>;
const IndexedTexture& require_texture(const TextureSlots& textures, unsigned slot);

class TextureLibrary {
public:
    explicit TextureLibrary(const std::filesystem::path& path);
    std::uint64_t size() const { return size_; }
    std::optional<IndexedTexture> read(std::optional<std::uint32_t> offset);

private:
    std::ifstream file_;
    std::uint64_t size_;
};
}
