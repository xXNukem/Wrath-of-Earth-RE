#include "player/weapon_state.h"
#include "player/player_state.h"
#include "resources/game_random.h"
#include "resources/item_catalog.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>

namespace woe {
void WeaponState::select(unsigned id) {
    if (id>=catalog.size()) throw std::out_of_range("Invalid weapon ID");
    selected_=id;
}

void WeaponState::cycle(int direction) {
    const auto count = static_cast<unsigned>(catalog.size());
    if (direction > 0) select((selected_ + 1) % count);
    if (direction < 0) select((selected_ + count - 1) % count);
}

std::uint16_t WeaponState::charge(WeaponSupply supply,const PlayerState& player) const {
    if (supply==WeaponSupply::unlimited) return 0xffff;
    if (supply==WeaponSupply::battery) return player.condition(SuitSystem::battery);
    return ammunition_.at(static_cast<unsigned>(supply));
}

bool WeaponState::collect_ammo(const ItemDescriptor& item) {
    if (!item.admitted || !item.automatic) return false;
    WeaponSupply supply;
    switch (item.effect) {
    case 0: supply=WeaponSupply::plasma; break;
    case 1: supply=WeaponSupply::rockets; break;
    case 3: supply=WeaponSupply::homing; break;
    default: return false;
    }
    auto& count=ammunition_.at(static_cast<unsigned>(supply));
    if (count==0xffff) return false;
    const auto gain = static_cast<unsigned>(item.magnitude) << 8;
    count = static_cast<std::uint16_t>(std::min(0xffffu, count + gain));
    return true;
}

void WeaponState::restore_plasma() {
    ammunition_[static_cast<unsigned>(WeaponSupply::plasma)]=0xffff;
}

void WeaponState::advance(unsigned ticks) {
    flash_.advance(ticks);
    reload_.advance(ticks);
}

unsigned WeaponState::consume_for_attack(bool attackMode,unsigned locks,unsigned freeRecords,
                                         PlayerState& player,GameRandom& random) {
    const auto& weapon=catalog[selected_];
    const bool guided=weapon.guidance==WeaponGuidance::homing;
    if (!attackMode || (guided && player.condition(SuitSystem::radar)<=0x4000) || !reload_.expired()) return 0;
    const bool powered=weapon.supply!=WeaponSupply::unlimited;
    if (powered && random.next()>(player.condition(SuitSystem::weapons)>>8)) return 0;
    if (powered && charge(weapon.supply,player)<=weapon.cost) {
        --selected_; // 3089h switches once, without retrying the new weapon.
        return 0;
    }
    const bool multiple=selected_==6;
    unsigned count=std::min(freeRecords,multiple ? 4u : 1u);
    if (guided) count=std::min(count,locks);
    if (!count) return 0;
    if (powered) {
        auto& reserve=weapon.supply==WeaponSupply::battery ? player.condition(SuitSystem::battery)
                       : ammunition_.at(static_cast<unsigned>(weapon.supply));
        reserve-=count*(multiple ? weapon.cost>>2 : weapon.cost);
    }
    flash_.restart(selected_==0 ? 120 : 20);
    reload_.restart(weapon.reloadTicks);
    return count;
}
}
