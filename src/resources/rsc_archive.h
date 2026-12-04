#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace woe {
struct RscEntry {
    std::uint32_t size;
    std::uint32_t metadata;
    std::uint32_t offset;
    std::string name;
};

class RscArchive {
public:
    explicit RscArchive(const std::filesystem::path& path);
    const std::vector<RscEntry>& entries() const { return entries_; }
    const RscEntry* find(std::string_view name) const;

    // Reads at most limit bytes from a resource-relative position.
    // Unknown names and positions past EOF throw std::out_of_range.
    std::vector<std::uint8_t> read(std::string_view name, std::uint64_t position = 0,
        std::uint64_t limit = std::numeric_limits<std::uint64_t>::max());

private:
    std::ifstream file_;
    std::vector<RscEntry> entries_;
};
}
