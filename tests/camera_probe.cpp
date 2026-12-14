#include "geometry/camera.h"
#include "world/level.h"
#include "resources/rsc_archive.h"

#include <cstdint>
#include <filesystem>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    woe::RscArchive archive(argv[1]);
    const auto projection = woe::CameraProjection::load(archive);
    woe::CameraPose pose{0, 0, 0};
    if (argc == 3)
        pose = woe::initial_camera_pose(woe::Level::load(archive, 0, std::filesystem::file_size(argv[2])));
    std::cout << pose.x << ' ' << pose.y << ' ' << pose.heading << '\n';
    for (auto heading : {int(pose.heading), 0, 1024, 2048, 3072, 4095, 4096}) {
        pose.heading = static_cast<std::uint16_t>(heading);
        for (auto ray : projection.rays(pose))
            std::cout << ray.heading << ' ' << ray.dx << ' ' << ray.dy << '\n';
    }
}
