#pragma once
#include "render/hud_state.h"
#include "resources/hud_resources.h"
#include "resources/shade_tables.h"
#include <vortex/core/graphics/indexed_blit.h>

namespace woe {
// BA58h anchors a masked piece at its first VGA plane, including for the mirrored hand.
struct VisorPiece {
    const HudPiece* piece{};
    int x{},y{};
    bool mirrored{};
    const std::uint8_t* translation{};
    bool operator==(const VisorPiece& other) const {
        return piece==other.piece && x==other.x && y==other.y &&
               mirrored==other.mirrored && translation==other.translation;
    }
    vortex::IndexedRect bounds() const;
    void compose(vortex::IndexedRect clip,const std::array<std::uint32_t,256>& palette,
                 std::vector<std::uint32_t>& screen) const;
};
using WeaponPieces=std::array<VisorPiece,4>;
WeaponPieces first_person_weapon(const HudResources&,const HudReadouts&,unsigned light);
}
