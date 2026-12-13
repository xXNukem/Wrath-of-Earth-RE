#include "geometry/camera.h"
#include "resources/rsc_archive.h"
#include "world/level.h"

#include <cstdint>
#include <vector>

namespace woe {
CameraPose initial_camera_pose(const Level& level) {
    return level.start_pose();
}

CameraProjection CameraProjection::load(RscArchive& archive) {
    return CameraProjection(loadCameraTables(archive));
}

ColumnRay CameraProjection::direction(std::uint16_t heading) const {
    return vortex::first_person::tableDirection(tables_.quarterTurn.data(), tables_.quarterTurn.size(), heading);
}

std::vector<ColumnRay> CameraProjection::rays(const CameraPose& pose, Viewport view) const {
    std::vector<ColumnRay> result;
    rays(pose,view,result);
    return result;
}

void CameraProjection::rays(const CameraPose& pose,Viewport view,std::vector<ColumnRay>& result) const {
    vortex::first_person::tableColumns(tables_.quarterTurn.data(), tables_.quarterTurn.size(),
        tables_.offsets.data(), scene_width, view.scale, pose.heading,result);
}
}
