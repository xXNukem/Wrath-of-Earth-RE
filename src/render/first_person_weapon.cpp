#include "render/first_person_weapon.h"
#include "player/weapon_state.h"
#include <stdexcept>
#include <vortex/core/math/fixed_point.h>

namespace woe {
vortex::IndexedRect VisorPiece::bounds() const {
    if (!piece) return {};
    return {mirrored ? x+1-int(piece->width) : x,y,int(piece->width),int(piece->height)};
}

void VisorPiece::compose(vortex::IndexedRect clip,const std::array<std::uint32_t,256>& palette,
                         std::vector<std::uint32_t>& screen) const {
    for (const auto& run:piece->runs) {
        const int col=x+(mirrored ? -int(run.x) : int(run.x));
        if (col<clip.x || col>=clip.x+clip.width) continue;
        const int top=y+int(run.y),begin=std::max(top,clip.y),end=std::min(top+int(run.length),clip.y+clip.height);
        if (end<=begin) continue;
        const auto* indices=piece->indices.data()+run.first_index+(begin-top);
        if (!vortex::composeIndexed({indices,1,end-begin,palette.data(),translation,-1},1,{0,0,1,end-begin},
                                    screen.data(),320,screen.size()/320,320,{col,begin,1,end-begin}))
            throw std::logic_error("Invalid masked visor piece");
    }
}

WeaponPieces first_person_weapon(const HudResources& hud,const HudReadouts& state,unsigned light) {
    WeaponPieces pieces{};
    if (!state.weapons || !state.shades) return pieces;
    const auto id=state.weapons->selected(), flash=state.weapons->flash_ticks();
    const auto table=state.shades->wall_table(light,127);
    const auto normal=table ? state.shades->translation(*table) : nullptr;
    const auto& bank=hud.bank.pieces;
    const bool attack=state.mode==HudMode::attack;
    const bool condenser=attack && !id && flash;
    if (condenser) {
        pieces[0]={&bank[47],200,127,false,normal};
        if (flash>=70) pieces[1]={&bank[54],200,120,false,state.shades->translation(0)};
    } else if (attack && id) {
        const bool right=id<4;
        const int recoil=flash ? 20 : 0;
        pieces[0]={&bank[47+id],right?228+recoil:32-recoil,30,false,normal};
        if (flash) pieces[1]={&bank[54+id],right?204:12,35,false,state.shades->translation(0)};
    }
    // BH at 8EB0h and 8F01h contains the signed row displacement.
    const int movingY=134+vortex::math::fixedFloor<2>(state.sceneRowOffset+1);
    if (!condenser) {
        if (state.useHandFrames) pieces[2]={&bank[29],164,65,false,normal};
        else pieces[2]={&bank[28],220,state.rightHandMoves?movingY:135,false,normal};
    }
    pieces[3]={&bank[28],99,state.rightHandMoves?135:movingY,true,normal};
    return pieces;
}
}
