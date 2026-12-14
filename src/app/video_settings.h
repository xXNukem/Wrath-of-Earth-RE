#pragma once

#include "geometry/viewport.h"
#include <vortex/core/graphics/display_layout.h>

#include <vector>

namespace woe {
struct VideoSettings {
    static constexpr int limit=24;
    static constexpr vortex::CanvasProfile canvas{320,240,240,4./3,960};
    int scale=2; // Zero selects the physical maximum.
    int aspect=0; // 4:3, 16:9, 21:9, desktop.
    int fov=0; // Zero keeps the original tabulated lens.
    bool fullscreen{}, gpu{}, automatic{}, vsync=true, helmetFrame=true;

    bool valid() const;
    bool operator==(const VideoSettings&) const;
    double ratio(vortex::DisplayExtent desktop) const;
    std::vector<int> modes(vortex::DisplayExtent desktop,vortex::DisplayExtent maximum) const;
    Viewport projection(vortex::DisplayExtent desktop,vortex::DisplayExtent maximum) const;
};
}
