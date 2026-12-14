#pragma once
#include "resources/weapon_catalog.h"
#include <vortex/core/rational_time.h>

#include <array>
#include <cstdint>
#include <filesystem>

namespace woe {
class GameRandom;
class PlayerState;
struct ItemDescriptor;

class WeaponState {
public:
    explicit WeaponState(const std::filesystem::path& exe) : catalog(load_weapon_catalog(exe)) {}
    const WeaponCatalog catalog;
    unsigned selected() const { return selected_; }
    void select(unsigned id);
    void cycle(int direction);
    std::uint16_t charge(WeaponSupply supply,const PlayerState& player) const;
    bool collect_ammo(const ItemDescriptor& item);
    void restore_plasma();
    std::uint16_t reload_ticks() const { return std::uint16_t(reload_.remaining()); }
    unsigned flash_ticks() const { return unsigned(flash_.remaining()); }
    void advance(unsigned ticks);

    // Account for a single DOS trigger evaluation. The caller supplies locked targets
    // and allocatable records, and receives the number of launches paid for.
    unsigned consume_for_attack(bool attackMode,unsigned locks,unsigned freeRecords,
                                PlayerState& player,GameRandom& random);
private:
    unsigned selected_{};
    vortex::Countdown flash_,reload_;
    std::array<std::uint16_t,3> ammunition_{};
};
}
