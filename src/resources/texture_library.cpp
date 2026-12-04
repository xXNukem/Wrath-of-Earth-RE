#include "resources/texture_library.h"
#include "resources/level.h"

#include <stdexcept>

namespace woe {
std::uint8_t IndexedTexture::wall(unsigned column, unsigned row) const {
    if (column >= 64 || row >= 64) throw std::out_of_range("Invalid wall texel");
    return indices[64 * column + row];
}

std::uint8_t IndexedTexture::plane(std::uint16_t si, std::uint16_t di) const {
    return indices[64 * (di >> 10) + (si >> 10)];
}

TextureLibrary::TextureLibrary(const std::filesystem::path& path)
    : file_(path, std::ios::binary | std::ios::ate) {
    const std::streamoff end = file_.tellg();
    if (end < 0) throw std::runtime_error("Cannot open texture library");
    if (end % 4096) throw std::runtime_error("Incomplete texture library block");
    size_ = static_cast<std::uint64_t>(end);
}

std::optional<IndexedTexture> TextureLibrary::read(const Level& level, unsigned slot) {
    const auto offset = level.library_offset(slot);
    if (!offset) return std::nullopt;
    IndexedTexture texture;
    const auto length = texture.indices.size();
    if (*offset % length || *offset > size_ || length > size_ - *offset)
        throw std::runtime_error("Texture reference outside library");
    file_.clear();
    file_.seekg(*offset);
    if (!file_.read(reinterpret_cast<char*>(texture.indices.data()), length))
        throw std::runtime_error("Incomplete library texture read");
    return texture;
}
}
