#pragma once

#include "geometry/viewport.h"
#include "world/camera_pose.h"
#include <vortex/render/first_person/raycast/tabulated_projection.h>
#include "resources/projection_tables.h"
#include <utility>
#include <vector>
#include <cstdint>

namespace woe {
class Level;
class RscArchive;

using ColumnRay = vortex::first_person::FixedDirection;

CameraPose initial_camera_pose(const Level& level);

class CameraProjection {
public:
    static CameraProjection load(RscArchive& archive);
    ColumnRay shot_direction(unsigned heading,int column) const { return direction((heading+tables_.offsets.at(column))&4094); }
    ColumnRay direction(std::uint16_t heading) const;
    std::vector<ColumnRay> rays(const CameraPose& pose, Viewport view=Viewport{}) const;

    void rays(const CameraPose&,Viewport,std::vector<ColumnRay>&) const;

private:
    explicit CameraProjection(CameraTables tables):tables_(std::move(tables)) {}
    CameraTables tables_;
};
}
