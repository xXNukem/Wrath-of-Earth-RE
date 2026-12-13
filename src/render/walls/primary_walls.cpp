#include "render/walls/primary_walls.h"
#include "world/level.h"
#include <stdexcept>

namespace woe {
using namespace vortex;

int face_offset(unsigned face) {
    switch (face) {
    case gridMinX: return 0;
    case gridMaxY: return 2;
    case gridMaxX: return 4;
    case gridMinY: return 6;
    default: throw std::logic_error("Invalid wall face");
    }
}

std::optional<first_person::GridCellShape> cell_shape(int kind) {
    if (kind==1 || kind==3) return first_person::GridCellShape::full;
    if (kind==2) return first_person::GridCellShape::quarterInset;
    return {};
}

int primary_wall_slot(const Level& level, int kind, unsigned appearance, unsigned face) {
    return level.primary_material(kind, appearance, face_offset(face));
}

first_person::GridWallProfile wall_profile(Viewport view) {
    // N_NORM:0020 and N_SETUP:82DB. The negative diagonal band keeps DI
    // even though the DOS corner handler complements AX.
    return {128,128,scene_height/2,view.scale,0x5b0000,0x54b6,64,16,gridMinX|gridMaxY,true};
}

first_person::GridWallPolicy wall_policy(const Level& level,IndexedLighting tables) {
    level.prepare_lighting();
    using namespace first_person;
    return {&level,[](const void* ctx,int x,int y) {
        const int kind=static_cast<const Level*>(ctx)->attribute(x,y,4);
        // Direct wall entries finish with A7=80h. Inset cells retain A7=1.
        return GridWallCell{kind,cell_shape(kind),kind!=1 && kind!=3,kind==2};
    },[](const void* ctx,int x,int y,int kind,unsigned face) {
        const auto& level=*static_cast<const Level*>(ctx);
        return primary_wall_slot(level,kind,level.attribute(x,y,3),face);
    },[](const void* ctx,int px,int py,int x,int y) {
        const auto& level=*static_cast<const Level*>(ctx);
        return GridBandTransition{level.attribute(px,py,2)!=0,(level.attribute(x,y,6)&1)!=0};
    },tables.withCells(&level,[](const void* ctx,int x,int y) {
        return static_cast<const Level*>(ctx)->scene_light(x,y);
    })};
}
}
