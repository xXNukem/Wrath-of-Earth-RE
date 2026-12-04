#include "resources/rsc_archive.h"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace woe {
namespace {
std::uint32_t little32(const std::uint8_t* bytes) {
    return std::uint32_t{bytes[0]} | (std::uint32_t{bytes[1]} << 8)
        | (std::uint32_t{bytes[2]} << 16) | (std::uint32_t{bytes[3]} << 24);
}

void read_exact(std::ifstream& file, std::uint8_t* dest, std::size_t size) {
    if (!file.read(reinterpret_cast<char*>(dest), size)) {
        throw std::runtime_error("Incomplete RSC read");
    }
}
}

RscArchive::RscArchive(const std::filesystem::path& path)
    : file_(path, std::ios::binary | std::ios::ate) {
    const std::streamoff end = file_.tellg();
    if (end < 0 || !file_.seekg(0)) {
        throw std::runtime_error("Cannot open or seek RSC archive");
    }
    const auto file_size = static_cast<std::uint64_t>(end);
    std::array<std::uint8_t, 2> header{};
    read_exact(file_, header.data(), header.size());
    const unsigned count = header[0] | (unsigned{header[1]} << 8);
    std::array<std::uint8_t, 25> record{};
    const auto directory_end = header.size() + count * record.size();
    if (directory_end > file_size) {
        throw std::runtime_error("Truncated RSC directory");
    }
    entries_.reserve(count);
    for (unsigned i = 0; i < count; ++i) {
        read_exact(file_, record.data(), record.size());
        const auto size = little32(record.data());
        const auto offset = little32(record.data() + 8);
        if (offset < directory_end || offset > file_size || size > file_size - offset) {
            throw std::runtime_error("Invalid RSC payload range");
        }
        const auto name = record.begin() + 12;
        const auto nul = std::find(name, record.end(), 0);
        if (nul == record.end()) {
            throw std::runtime_error("Unterminated RSC name");
        }
        entries_.push_back({size, little32(record.data() + 4), offset, std::string(name, nul)});
    }
}

const RscEntry* RscArchive::find(std::string_view name) const {
    const auto it = std::find_if(entries_.begin(), entries_.end(),
        [name](const RscEntry& entry) { return entry.name == name; });
    return it == entries_.end() ? nullptr : &*it;
}

std::vector<std::uint8_t> RscArchive::read(std::string_view name, std::uint64_t position,
                                           std::uint64_t limit) {
    const auto* entry = find(name);
    if (!entry) {
        throw std::out_of_range("Unknown RSC resource");
    }
    if (position > entry->size) {
        throw std::out_of_range("Position past RSC resource end");
    }
    const auto length = std::min(limit, entry->size - position);
    if (!length) {
        return {};
    }
    file_.clear();
    if (!file_.seekg(static_cast<std::streamoff>(entry->offset + position))) {
        throw std::runtime_error("Cannot seek RSC resource");
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    read_exact(file_, bytes.data(), bytes.size());
    return bytes;
}
}
