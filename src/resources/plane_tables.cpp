#include "resources/plane_tables.h"
#include "resources/normal_palette.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/color.h>

namespace woe {
PlaneTables load_plane_tables(RscArchive& archive, const NormalPalette& palette) {
    PlaneTables tables;
    constexpr int rows = scene_height / 2;
    const auto distances = archive.read("N_SETUP.DRV", 0x82db, rows * 4);
    if (distances.size()!=rows*4) throw std::runtime_error("Incomplete plane distance table");
    for (int i = 0; i < 256; ++i) {
        const auto rgb = palette.rgb8(i);
        tables.colors[i] = vortex::packOpaqueRgb(rgb[0], rgb[1], rgb[2]);
    }
    for (int r = 0; r < rows; ++r) {
        const auto* p = distances.data() + r * 4;
        const auto value = p[0] | (p[1] << 8) | (p[2] << 16) | (std::uint32_t(p[3]) << 24);
        if (!value || value > 0x5b0000) throw std::runtime_error("Invalid plane row distance");
        tables.distances[r] = int(value);
    }
    return tables;
}

}
