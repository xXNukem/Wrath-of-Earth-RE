#pragma once

#include "resources/projectile_catalog.h"
#include <cstdint>
#include <filesystem>
#include <vector>

namespace woe {
// Twelve-byte FS descriptor selected by the actor's level-local sprite base.
struct ActorProfile {
    std::array<std::uint8_t,12> raw;
    unsigned sprite_base() const { return raw[0] | (unsigned(raw[1]) << 8); }
    unsigned action_frame() const { return raw[2]; }
    unsigned contact_class() const { return raw[6]; }
};

class ActorCatalog {
public:
    static ActorCatalog load(const std::filesystem::path& executable);
    const ActorProfile& profile(unsigned level, unsigned spriteBase) const;
    const ProjectileDefinition& projectile(unsigned selector) const { return shots_.at(selector&0x3f); }
    unsigned contact_argument(unsigned kind) const { return contactArguments_.at(kind); }
    unsigned bearing(unsigned sector) const { return bearings_.at(2*sector); }
    bool detects(unsigned facing,unsigned sector) const {
        return sectors_.at(2*facing)==sector || sectors_.at(2*facing+1)==sector;
    }
    bool admits_sight(std::uint8_t a9) const {
        const unsigned kind=a9>>4;
        // FS:58A0h is past the file-backed table. DOS measured 7Bh there (blocked).
        return kind<visibility_.size() && visibility_[kind]==1;
    }
    const auto& profiles(unsigned level) const { return levels_.at(level); }
private:
    ProjectileCatalog shots_;
    std::array<std::uint16_t,5> contactArguments_;
    std::array<std::uint8_t,16> bearings_,sectors_;
    std::array<std::uint8_t,15> visibility_;
    std::array<std::vector<ActorProfile>,12> levels_;
};
}
