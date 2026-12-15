#pragma once

#include "localization/catalog.h"

#include <filesystem>
#include <string>
#include <vector>

namespace woe {
struct OriginalFiles {
    std::filesystem::path directory;
    std::vector<std::string> missing;

    bool contains(const std::filesystem::path& file) const;
    std::string instructions(Language language) const;
};

// Both inputs are absolute directories. Return the first complete installation
// or the closest match (in priority order on ties) for the repair dialog.
OriginalFiles locate_original(std::filesystem::path base, const std::filesystem::path& development = {});
}
