#include "game/camera.h"
#include "resources/level.h"
#include "resources/rsc_archive.h"
#include <stdexcept>

namespace woe {
namespace {
using Bytes = std::vector<std::uint8_t>;

unsigned word(const Bytes& data, std::size_t offset) {
    return data.at(offset) | (unsigned(data.at(offset + 1)) << 8);
}

std::uint32_t dword(const Bytes& data, std::size_t offset) {
    return word(data, offset) | (std::uint32_t(word(data, offset + 2)) << 16);
}
}

CameraPose initial_camera_pose(const Level& level) {
    const auto& data = level.decoded();
    constexpr auto start = 0x28000 + 0x1c00 + 0x7818;
    return {dword(data, start), dword(data, start + 4),
            static_cast<std::uint16_t>(word(data, start + 8) & 4095)};
}

CameraProjection CameraProjection::load(RscArchive& archive) {
    constexpr unsigned base = 0x62db;
    const auto quarter = archive.read("N_SETUP.DRV", base, 4096);
    const auto angles = archive.read("N_SETUP.DRV", base + (0xdcca - 0xbb82), scene_width * 2);
    CameraProjection projection;
    for (unsigned i = 0; i < projection.quarter_turn_.size(); ++i) {
        const auto value = dword(quarter, 4 * i);
        if (value > 65536) throw std::runtime_error("Invalid camera direction component");
        projection.quarter_turn_[i] = static_cast<std::int32_t>(value);
    }
    for (unsigned i = 0; i < scene_width; ++i) {
        const int value = word(angles, 2 * i);
        projection.offsets_[i] = value < 32768 ? value : value - 65536;
    }
    return projection;
}

std::array<ColumnRay, scene_width> CameraProjection::rays(const CameraPose& pose) const {
    std::array<ColumnRay, scene_width> result;
    for (unsigned i = 0; i < result.size(); ++i) {
        const auto angle = static_cast<std::uint16_t>(unsigned(pose.heading + offsets_[i]) & 4095);
        const auto index = angle & 1023;
        const auto s = quarter_turn_[index];
        const auto c = quarter_turn_[1023 - index];
        switch (angle >> 10) {
        case 0: result[i] = {angle, c, s}; break;
        case 1: result[i] = {angle, -s, c}; break;
        case 2: result[i] = {angle, -c, -s}; break;
        case 3: result[i] = {angle, s, -c}; break;
        }
    }
    return result;
}
}
