#include "localization/catalog.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace woe::localization {
unsigned letter(std::string_view text, std::size_t& bytes) {
    bytes = 1;
    if (text.empty()) return 255;
    const auto c = static_cast<unsigned char>(text.front());
    if (c == ' ') return 253;
    if (c == '|' || c == '\n') return 254;
    if (c < 128) {
        const auto i = alphabet.find(char(c >= 'a' && c <= 'z' ? c-'a'+'A' : c));
        return i == alphabet.npos ? 255 : unsigned(i);
    }
    // Only the two-byte Latin-1 subset used by these two DOS fonts.
    if (text.size() < 2) return 255;
    constexpr std::string_view upper = "ÁÉÍÓÚÑÜ¿¡", lower = "áéíóúñü¿¡";
    for (std::size_t i = 0; i < upper.size(); i += 2) {
        if (upper.substr(i,2) == text.substr(0,2) || lower.substr(i,2) == text.substr(0,2)) {
            bytes = 2;
            return acute + unsigned(i/2);
        }
    }
    return 255;
}

Text encode(std::string_view utf8) {
    Text result;
    while (!utf8.empty()) {
        std::size_t bytes;
        const auto code = letter(utf8,bytes);
        if (code == 255) throw std::invalid_argument("Unsupported translation glyph");
        result.push_back(static_cast<std::uint8_t>(code));
        utf8.remove_prefix(bytes);
    }
    return result;
}

const std::vector<Entry>& entries() {
    static const std::vector<Entry> table{
#include "localization/spanish.inc"
    };
    return table;
}

namespace {
// FNV-1a over the original glyph IDs. 2Ch in a briefing is FEh after
// HudSession::prepare_text. Durations and script operands never enter the key.
constexpr std::uint64_t pickupPrefix = 0x742508edf7b750faULL;

std::uint64_t fingerprint(Text::const_iterator begin, Text::const_iterator end) {
    std::uint64_t value = 14695981039346656037ULL;
    for (auto it = begin; it != end; ++it)
        value = (value ^ (*it == 44 ? 254 : *it)) * 1099511628211ULL;
    return value;
}

struct Translation {
    const Entry* source;
    Text label;
};

const Translation* find(const Text& original) {
    static const auto index = [] {
        std::map<std::uint64_t,Translation> result;
        for (const auto& e : entries()) {
            if (e.spanish.empty()) continue;
            auto label = encode(e.spanish);
            if (!result.emplace(e.fingerprint,Translation{&e,label}).second)
                throw std::logic_error("Duplicate translation");
            if (e.id.front() == 'I') {
                // N_SETUP.DRV has the same ten-glyph prefix before every pickup.
                auto pickup = encode("Recogido - ");
                pickup.insert(pickup.end(),label.begin(),label.end());
                // The suffix is a DOS string, so combine the fingerprints at
                // lookup instead of retaining a copy of the owner's item names.
                if (!result.emplace(pickupPrefix ^ e.fingerprint, Translation{&e,std::move(pickup)}).second)
                    throw std::logic_error("Duplicate pickup translation");
            }
        }
        return result;
    }();
    auto key = fingerprint(original.begin(),original.end());
    if (original.size() > 10 && fingerprint(original.begin(),original.begin()+10) == pickupPrefix)
        key = pickupPrefix ^ fingerprint(original.begin()+10,original.end());
    const auto it = index.find(key);
    return it == index.end() ? nullptr : &it->second;
}
}

const Entry* entry(const Text& original) {
    const auto* match = find(original);
    return match ? match->source : nullptr;
}

const Text& translate(Language language, const Text& original) {
    if (language == Language::spanish) {
        if (const auto* match = find(original)) return match->label;
    }
    return original;
}
}
