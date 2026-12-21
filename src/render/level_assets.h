#pragma once

#include "resources/projection_tables.h"
#include "geometry/camera.h"
#include "resources/plane_tables.h"
#include "resources/item_catalog.h"
#include "resources/actor_catalog.h"
#include "resources/texture_library.h"
#include "resources/rsc_archive.h"
#include "resources/normal_palette.h"
#include "resources/panorama.h"
#include "resources/shade_tables.h"
#include "world/level.h"

#include <filesystem>
#include <memory>

namespace woe {
struct LevelContents {
    Level level;
    TextureSlots textures;
    Panorama sky;
};

// Shared level and rendering resources. Simulation updates runtime door state between frames.
struct LevelAssets {
private:
    std::filesystem::path directory_;
    RscArchive archive_;
    TextureLibrary library_;
    std::shared_ptr<ScenarioState> session_;
    std::shared_ptr<CombatLighting> lighting_;
    Level load_level(unsigned number);
    LevelAssets(const std::filesystem::path&, unsigned, std::shared_ptr<ScenarioState>, std::shared_ptr<const HudBank>, std::shared_ptr<CombatLighting>);
public:
    static LevelAssets load(const std::filesystem::path& directory, unsigned number = 0, std::shared_ptr<ScenarioState> session = {},
                            std::shared_ptr<const HudBank> commonBank = {}, std::shared_ptr<CombatLighting> lighting = {});
    RscArchive& archive() { return archive_; }
    const std::filesystem::path& directory() const { return directory_; }
    bool set_flash(const Rgb& dac);
    bool apply_palette(const CombatLighting&,const Rgb& flash);
    LevelContents prepare_level(unsigned number);
    void install(LevelContents&& next) noexcept;
    // Optional launch override, read only by a Vortex lighting scene.
    std::filesystem::path lightingProfile;
    ActorCatalog actors;
    Level level;
    ItemCatalog items;
    std::shared_ptr<const HudBank> commonBank;
    NormalPalette palette;
    ShadeTables shade_tables;
    CameraProjection camera;
    GridSlopes slopes;
    PlaneTables planes;
    TextureSlots textures;
    Panorama sky;
};
}
