#pragma once

#include "game/camera.h"
#include "resources/texture_library.h"
#include <atomic>
#include <vector>

namespace vortex::first_person { class RenderWorkers; }
namespace woe {
class Panorama;
class ShadeTables;
struct WallFrame;
struct NormalPalette;
using VisitedCells = std::array<std::atomic_bool, 128 * 128>;
using TextureSlots = std::vector<std::optional<IndexedTexture>>;
struct PlaneTables {
    std::array<int,scene_height / 2> distances;
    std::array<std::uint32_t,256> colors;
};
struct PlaneInterval {
    int row, begin, end, x, y, dx, dy;
    int floorSlot, ceilingSlot; // -1 is the unvisited fill.
    std::optional<unsigned> shadeTable;
};
using PlaneVisitor = void (*)(void*, const PlaneInterval&);
PlaneTables load_plane_tables(RscArchive& archive, const NormalPalette& palette);
void render_horizontal_planes(const PlaneTables& tables, const Level& level,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame, PlaneVisitor visitor = nullptr, void* context = nullptr,
                              const ShadeTables* shades = nullptr);
void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame);
}
