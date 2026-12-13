#include "render/first_person_weapon.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "resources/shade_tables.h"

#include <vortex/core/math/fixed_point.h>

#include <cstdint>

namespace woe {
WeaponPieces first_person_weapon(const HudResources& hud,const HudReadouts& state,unsigned light) {
    WeaponPieces pieces{};
    if (!state.weapons || !state.shades) return pieces;
    const auto id=state.weapons->selected(), flash=state.weapons->flash_ticks();
    const bool infrared = state.player && state.player->infrared_active();
    const auto body = infrared ? state.shades->translation(24)
                               : state.shades->lighting().resolve(light,127).translation;
    const auto flare = state.shades->translation(infrared ? 31 : 0);
    const auto& bank=hud.bank.pieces;
    const bool attack=state.mode==HudMode::attack;
    const bool condenser=attack && !id && flash;
    if (condenser) {
        pieces[0]={&bank[47],200,127,false,body};
        if (flash>=70) pieces[1]={&bank[54],200,120,false,flare};
    } else if (attack && id) {
        const bool right=id<4;
        const int recoil=flash ? 20 : 0;
        pieces[0]={&bank[47+id],right?228+recoil:32-recoil,30,false,body};
        if (flash) pieces[1]={&bank[54+id],right?204:12,35,false,flare};
    }
    // BH at 8EB0h and 8F01h contains the signed row displacement.
    const auto offset = static_cast<std::int64_t>(state.sceneRowOffset) + 1;
    const int movingY = 134 + static_cast<int>(vortex::math::fixedFloor<2>(offset));
    if (!condenser) {
        if (state.useHandFrames) pieces[2]={&bank[29],164,65,false,body};
        else pieces[2]={&bank[28],220,state.rightHandMoves?movingY:135,false,body};
    }
    pieces[3]={&bank[28],99,state.rightHandMoves?135:movingY,true,body};
    return pieces;
}
}
