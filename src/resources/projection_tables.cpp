#include "resources/projection_tables.h"
#include "resources/dos_data.h"
#include "resources/rsc_archive.h"

#include <array>
#include <cstdint>
#include <stdexcept>

namespace woe {
CameraTables loadCameraTables(RscArchive& archive) {
    constexpr unsigned base = 0x62db;
    const auto quarter = archive.read("N_SETUP.DRV", base, 4096);
    const auto angles = archive.read("N_SETUP.DRV", base + (0xdcca - 0xbb82), scene_width * 2);
    CameraTables projection;
    for (unsigned i = 0; i < projection.quarterTurn.size(); ++i) {
        const auto value = dos_data::dword(quarter, 4 * i);
        if (value > 65536) throw std::runtime_error("Invalid camera direction component");
        projection.quarterTurn[i] = static_cast<std::int32_t>(value);
    }
    for (unsigned i = 0; i < scene_width; ++i) {
        const int value = dos_data::word(angles, 2 * i);
        projection.offsets[i] = value < 32768 ? value : value - 65536;
    }
    return projection;
}

GridSlopes load_grid_slopes(RscArchive& archive) {
    const auto bytes=archive.read("N_SETUP.DRV",0x72db,4096);
    if (bytes.size()!=4096) throw std::runtime_error("Incomplete grid slope table");
    std::array<int,1024> slopes;
    for (unsigned i=0;i<slopes.size();++i) {
        const auto slope = dos_data::dword(bytes, 4 * i);
        if (slope>0x28bea34) throw std::runtime_error("Invalid grid slope");
        slopes[i]=int(slope);
    }
    return slopes;
}
}
