#include "resources/shade_tables.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace woe {
ShadeTables::ShadeTables(RscArchive& archive) {
    constexpr unsigned table_offset = 0x8623;
    constexpr unsigned selector_offset = 0xa623;
    constexpr unsigned selector_bytes = 32 * 128 * 2;
    constexpr unsigned length = selector_offset - table_offset + selector_bytes;
    const auto bytes = archive.read("N_SETUP.DRV", table_offset, length);
    if (bytes.size() != length)
        throw std::runtime_error("Truncated N_SETUP.DRV shading data");

    auto cursor = bytes.begin();
    for (auto& table : tables_) {
        std::copy_n(cursor, table.size(), table.begin());
        cursor += table.size();
    }
    // Startup adds 3000h to each little-endian relative table offset.
    for (auto& row : selectors_) {
        for (auto& table : row) {
            if (cursor[0] != 0 || cursor[1] >= 16)
                throw std::runtime_error("Invalid N_SETUP.DRV static shade selector");
            table = cursor[1];
            cursor += 2;
        }
    }
}

std::optional<unsigned> ShadeTables::wall_table(unsigned a0, unsigned projected_scale) const {
    return lighting().resolve(a0,projected_scale).table;
}

std::optional<unsigned> ShadeTables::plane_table(unsigned a0, unsigned row) const {
    if (row >= 82) throw std::out_of_range("Plane shade row");
    return lighting().resolve(a0,row).table;
}

std::uint8_t ShadeTables::translate(unsigned table, std::uint8_t texel) const {
    return tables_.at(table)[texel];
}
}
