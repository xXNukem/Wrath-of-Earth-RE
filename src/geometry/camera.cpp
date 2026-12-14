#include "geometry/camera.h"
#include "resources/rsc_archive.h"
#include "world/level.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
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

std::vector<ColumnRay> CameraProjection::rays(const CameraPose& pose, const Viewport& view) const {
    std::vector<ColumnRay> result;
    rays(pose,view,result);
    return result;
}

Viewport CameraProjection::calibrate(Viewport view,const PlaneTables& planes) const {
    // Preserve the measured DOS offsets in the original 256-column interval.
    if (view.tables && view.focal==scene_focal_pixels) {
        auto tables=std::make_shared<ViewTables>(*view.tables);
        std::copy(tables_.offsets.begin(),tables_.offsets.end(),tables->offsets.begin()+(view.columns-scene_width)/2);
        std::copy(planes.distances.begin(),planes.distances.end(),tables->distances.begin());
        view.tables=std::move(tables);
    }
    return view;
}

void CameraProjection::rays(const CameraPose& pose,const Viewport& view,std::vector<ColumnRay>& result) const {
    vortex::first_person::tableColumns(tables_.quarterTurn.data(), tables_.quarterTurn.size(),
        view.tables ? view.tables->offsets.data() : tables_.offsets.data(), view.columns, view.scale, pose.heading,result);
}
}
