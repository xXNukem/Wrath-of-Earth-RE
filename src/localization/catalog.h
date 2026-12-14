#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace woe {
enum class Language { english, spanish };

namespace localization {
using Text = std::vector<std::uint8_t>;

struct Entry {
    std::string_view id;
    std::uint64_t fingerprint;
    std::string_view voice;
    std::string_view spanish;
};

// The game font is unicase. FD and FE encode spacing and hard breaks.
inline constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!)(?-,.'";
inline constexpr unsigned acute = 45, enye = 50, diaeresis = 51, question = 52, exclamation = 53;
inline constexpr unsigned base[] = {0, 4, 8, 14, 20, 13, 20, 39, 36};
unsigned letter(std::string_view utf8, std::size_t& bytes);
Text encode(std::string_view utf8);

// Stable, read-only catalogue. A miss borrows the caller's original byte stream.
const Text& translate(Language language, const Text& original);
const Entry* entry(const Text& original);
const std::vector<Entry>& entries();
std::string ui(Language language, std::string_view source);
}
}
