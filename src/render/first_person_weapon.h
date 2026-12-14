#pragma once
#include "render/hud_state.h"
#include "resources/hud_resources.h"
#include <vortex/core/graphics/indexed_runs.h>

#include <array>

namespace woe {
// BA58h anchors a masked piece at its first VGA plane, including for the mirrored hand.
using VisorPiece=vortex::IndexedPiece;
using WeaponPieces=std::array<VisorPiece,4>;
WeaponPieces first_person_weapon(const HudResources&,const HudReadouts&,unsigned light,
                                 int width=HudScreen::width,bool frame=true);
}
