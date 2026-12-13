#include "resources/plane_tables.h"
#include "resources/dos_data.h"
#include "resources/normal_palette.h"
#include "resources/rsc_archive.h"
#include <vortex/core/graphics/indexed_palette.h>

#include <cstddef>
#include <stdexcept>

namespace woe {
PlaneTables load_plane_tables(RscArchive& archive, const NormalPalette& palette) {
    PlaneTables tables;
    const auto rows = tables.distances.size();
    const auto distances = archive.read("N_SETUP.DRV", 0x82db, rows * 4);
    if (distances.size()!=rows*4) throw std::runtime_error("Incomplete plane distance table");
    tables.colors=vortex::palette::pack(palette.dac,vortex::ChannelEncoding::nearestSixBits);
    for (std::size_t r = 0; r < rows; ++r) {
        const auto value = dos_data::dword(distances, 4 * r);
        if (!value || value > scene_size_numerator) throw std::runtime_error("Invalid plane row distance");
        tables.distances[r] = int(value);
    }
    return tables;
}

}
