#pragma once

#include "game/camera.h"
#include "resources/texture_library.h"
#include <atomic>
#include <vector>

namespace vortex::first_person { class RenderWorkers; }
namespace woe {
class Panorama;
struct WallFrame;
struct NormalPalette;
using VisitedCells = std::array<std::atomic_bool, 128 * 128>;
using TextureSlots = std::vector<std::optional<IndexedTexture>>;
void render_horizontal_planes(RscArchive& archive, const Level& level, const NormalPalette& palette,
                              const TextureSlots& textures, const Panorama& sky, CameraPose pose, ColumnRay forward,
                              const VisitedCells& visited, vortex::first_person::RenderWorkers& workers,
                              WallFrame& frame);
}
