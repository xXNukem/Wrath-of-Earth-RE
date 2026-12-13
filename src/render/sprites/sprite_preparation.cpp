#include "render/sprites/sprite_preparation.h"

namespace woe {
vortex::sprites::IndexedProjection sprite_projection(const CameraPose& pose, const ColumnRay& forward,
                                                     Viewport view) {
    return {pose.x, pose.y, forward.dx, forward.dy, scene_width, scene_height, view.scale,
            176, 0x5b0000, 0x54b6};
}

vortex::sprites::IndexedActorBatch actor_batch(const vortex::sprites::Bank& bank,
    const std::vector<WorldSprite>& sprites,const CameraPose& pose) {
    // The directional group wraps in CL before adding the profile base.
    return {bank,sprites.size(),{pose.heading,4096,8,256},[&sprites](std::size_t i) {
        const auto& s=sprites[i];
        return vortex::sprites::IndexedActor{{s.x,s.y,s.base,s.group,s.orientation},s.light,s.live_table,
            s.alternate ? std::optional<std::uint8_t>{255} : std::nullopt};
    }};
}
}
