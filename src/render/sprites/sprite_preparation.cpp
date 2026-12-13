#include "render/sprites/sprite_preparation.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
vortex::sprites::IndexedProjection sprite_projection(const CameraPose& pose, const ColumnRay& forward,
                                                     Viewport view) {
    return {pose.x, pose.y, forward.dx, forward.dy, scene_width, scene_height, view.scale,
            scene_focal_pixels, scene_size_numerator, scene_near_depth};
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
