#pragma once

#include "resources/projection_tables.h"
#include "geometry/camera.h"
#include "resources/plane_tables.h"
#include "resources/texture_library.h"
#include "resources/normal_palette.h"
#include "resources/panorama.h"
#include "resources/shade_tables.h"
#include "world/level.h"

namespace woe {
// Immutable inputs shared by simulation and both render backends.
struct LevelAssets {
    static LevelAssets load(const std::filesystem::path& directory);
    Level level;
    NormalPalette palette;
    ShadeTables shade_tables;
    CameraProjection camera;
    GridSlopes slopes;
    PlaneTables planes;
    TextureSlots textures;
    Panorama sky;
};
}
