#pragma once

#include "resources/sound.h"

#include <vortex/audio/mixer.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace woe {
class RscArchive;

std::vector<Sound> read_movie_sounds(RscArchive&, std::string_view movie);

struct SoundBank {
    static constexpr int rate = 12658;
    static constexpr unsigned block = 400;
    static SoundBank load(RscArchive&, const std::filesystem::path& executable);
    std::optional<std::size_t> sample(Sound) const;

    std::map<std::pair<SoundKind, std::uint16_t>, std::size_t> first;
    std::vector<vortex::audio::Sample> samples;
};
}
