#pragma once
#include <cstdint>

namespace woe {
struct CameraPose {
    std::uint32_t x, y; // Raw 16.16 cell coordinates.
    std::uint16_t heading;
};

}
