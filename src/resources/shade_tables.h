#pragma once

#include <vortex/core/graphics/indexed_lighting.h>
#include <array>
#include <cstdint>
#include <optional>

namespace woe {
class RscArchive;

class ShadeTables {
public:
    explicit ShadeTables(RscArchive& archive);
    // N_SETUP addresses only the first sixteen tables for world surfaces.
    // The upper sixteen remain available for live sprite selectors.
    vortex::IndexedLighting lighting() const { return {selectors_,tables_,16}; }
    // A0 outside the confirmed static rows has no static selection.
    std::optional<unsigned> wall_table(unsigned a0, unsigned projected_scale) const;
    // Horizon-relative row 0..81 for either surface.
    std::optional<unsigned> plane_table(unsigned a0, unsigned row) const;
    std::uint8_t translate(unsigned table, std::uint8_t texel) const;

    const std::uint8_t* translation(unsigned table) const { return tables_.at(table).data(); }

private:
    std::array<std::array<std::uint8_t, 256>, 32> tables_;
    std::array<std::array<std::uint8_t, 128>, 32> selectors_;
};
}
