#pragma once

#include "localization/catalog.h"

#include <cstdint>
#include <map>

namespace woe {
class LevelData;
namespace localization {
class Captions {
public:
    // The returned text remains valid until a language change. Never accessed
    // by the audio thread. The level supplies English dialogue on demand.
    const Text& get(Language language, std::uint16_t voice, const LevelData& level);
private:
    Language language_ = Language::english;
    std::map<std::uint16_t,Text> lines_;
};
}
}
