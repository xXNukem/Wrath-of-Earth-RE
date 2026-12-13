#pragma once

#include "resources/dos_data.h"
#include "resources/projectile_catalog.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace woe {
// Twelve-byte FS descriptor selected by the actor's level-local sprite base.
struct ActorProfile {
    std::array<std::uint8_t,12> raw;
    unsigned sprite_base() const { return dos_data::word(raw, 0); }
    unsigned action_frame() const { return raw[2]; }
    unsigned contact_class() const { return raw[6]; }
};

class ActorCatalog {
public:
    static ActorCatalog load(const std::filesystem::path& executable);
    const ActorProfile& profile(unsigned level, unsigned spriteBase) const;
    const ProjectileDefinition& projectile(unsigned selector) const { return shots_.at(selector&0x3f); }
    unsigned contact_argument(unsigned kind) const { return contactArguments_.at(kind); }
    unsigned bearing(unsigned sector) const { return bearings_[direction_offset(sector)]; }
    bool detects(unsigned facing, unsigned sector) const {
        const auto start = direction_offset(facing);
        return sectors_[start] == sector || sectors_[start + 1] == sector;
    }
    bool admits_sight(std::uint8_t a9) const {
        const unsigned kind=a9>>4;
        // FS:58A0h is past the file-backed table. DOS measured 7Bh there (blocked).
        return kind<visibility_.size() && visibility_[kind]==1;
    }
    const auto& profiles(unsigned level) const { return levels_.at(level); }
private:
    static constexpr unsigned directions = 8;
    static unsigned direction_offset(unsigned direction) {
        if (direction >= directions) throw std::out_of_range("Actor direction outside the eight sectors");
        return 2 * direction;
    }
    ProjectileCatalog shots_;
    std::array<std::uint16_t,5> contactArguments_;
    std::array<std::uint8_t, 2 * directions> bearings_, sectors_;
    std::array<std::uint8_t,15> visibility_;
    std::array<std::vector<ActorProfile>,12> levels_;
};
}
