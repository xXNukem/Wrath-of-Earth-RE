#include "render/first_person_weapon.h"
#include "player/player_state.h"
#include "player/weapon_state.h"
#include "resources/shade_tables.h"

#include <vortex/core/math/fixed_point.h>

#include <algorithm>
#include <cstdint>

namespace woe {
WeaponPieces first_person_weapon(const HudResources& hud,const HudReadouts& state,unsigned light,
                                 int width,bool frame) {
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
    const auto anchor=[width](int x){return x*width/HudScreen::width;};
    // Keep the original pixel aspect. The open view has no console to
    // hide the cut wrists, so place them between the scales and portrait.
    constexpr int bottom=HudScreen::height;
    const int portrait=width-HudScreen::width+HudResources::portrait_x;
    if (condenser) {
        const int x=frame ? anchor(200) : std::min(width/2+4,portrait-int(bank[47].width));
        const int y=frame ? 127 : bottom-int(bank[47].height);
        pieces[0]={&bank[47],x,y,false,body};
        if (flash>=70) pieces[1]={&bank[54],x,y-7,false,flare};
    } else if (attack && id) {
        const bool right=id<4;
        const int recoil=flash ? 20 : 0;
        // The side mount and its flare share a fixed attachment point.
        const int margin=frame ? anchor(HudResources::visor_x) : 0;
        const int x=right ? width-margin-int(bank[47+id].width) : margin;
        // The bare edge also carries the compact and IR icons through row 50.
        const int y=frame ? 30 : 52;
        pieces[0]={&bank[47+id],x+(right?recoil:-recoil),y,false,body};
        if (flash) pieces[1]={&bank[54+id],x-(right?24:20),y+5,false,flare};
    }
    // BH at 8EB0h and 8F01h contains the signed row displacement.
    const auto offset = static_cast<std::int64_t>(state.sceneRowOffset) + 1;
    const int movingY = 134 + static_cast<int>(vortex::math::fixedFloor<2>(offset));
    const auto wrist=[&](int row) {
        // Preserve the stride displacement with the seam below the screen.
        return frame ? row : bottom-int(bank[28].height)+std::max(0,row-132);
    };
    constexpr int lastScale=HudResources::gauge_x.back()+5;
    const int left=frame ? anchor(99) : std::max(width/2-32,lastScale+int(bank[28].width));
    pieces[3]={&bank[28],left,wrist(state.rightHandMoves?135:movingY),true,body};
    if (!condenser && state.useHandFrames) {
        const int x=frame ? anchor(164) : std::min(width/2,portrait-int(bank[29].width));
        pieces[2]={&bank[29],x,frame ? 65 : bottom-int(bank[29].height),false,body};
    } else if (!condenser) {
        const int x=frame ? anchor(220) : std::min(width/2+31,portrait-int(bank[28].width));
        pieces[2]={&bank[28],x,wrist(state.rightHandMoves?movingY:135),false,body};
    }
    if (!infrared)
        for (auto i : {0, 2, 3})
            pieces[i].gain = state.weaponGain;
    return pieces;
}
}
