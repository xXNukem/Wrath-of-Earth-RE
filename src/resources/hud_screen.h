#pragma once

#include "resources/normal_palette.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace woe {
class RscArchive;

// WOE.EXE 576Ah reads these screens as one indexed 320 x 240 stream.
struct HudScreen {
    static constexpr int width = 320, height = 240;
    std::array<std::uint8_t, width * height> indices;
    std::array<Rgb, 256> file_palette;

    static HudScreen load(RscArchive& archive, std::string_view name);
};
}
