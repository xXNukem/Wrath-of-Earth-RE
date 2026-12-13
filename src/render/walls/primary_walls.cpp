#include "render/walls/primary_walls.h"
#include "world/level.h"

#include <optional>
#include <stdexcept>

namespace woe {
namespace first_person = vortex::first_person;

int face_offset(unsigned face) {
    switch (face) {
    case vortex::gridMinX: return 0;
    case vortex::gridMaxY: return 2;
    case vortex::gridMaxX: return 4;
    case vortex::gridMinY: return 6;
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
    return {128, 128, scene_height/2, view.scale, scene_size_numerator, scene_near_depth,
            64, 16, vortex::gridMinX | vortex::gridMaxY, true};
}

first_person::GridWallPolicy wall_policy(const Level& level,vortex::IndexedLighting tables) {
    level.prepare_lighting();
    return {&level,[](const void* ctx,int x,int y) {
        const int kind=static_cast<const Level*>(ctx)->attribute(x,y,4);
        // Direct wall entries finish with A7=80h. Inset cells retain A7=1.
        return first_person::GridWallCell{kind,cell_shape(kind),kind!=1 && kind!=3,kind==2};
    },[](const void* ctx,int x,int y,int kind,unsigned face) {
        const auto& level=*static_cast<const Level*>(ctx);
        return primary_wall_slot(level,kind,level.attribute(x,y,3),face);
    },[](const void* ctx,int px,int py,int x,int y) {
        const auto& level=*static_cast<const Level*>(ctx);
        return first_person::GridBandTransition{level.attribute(px,py,2)!=0,(level.attribute(x,y,6)&1)!=0};
    },tables.withCells(&level,[](const void* ctx,int x,int y) {
        return static_cast<const Level*>(ctx)->scene_light(x,y);
    })};
}
}
