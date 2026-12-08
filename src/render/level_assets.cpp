#include "render/level_assets.h"
#include "resources/rsc_archive.h"
#include <utility>

namespace woe {
LevelAssets LevelAssets::load(const std::filesystem::path& directory, unsigned number) {
    RscArchive archive(directory / "WOE.RSC");
    TextureLibrary library(directory / "WOE.LIB");
    auto level = Level::load(archive, number, library.size());
    auto palette = NormalPalette::load(archive, directory / "WOE.EXE");
    auto planes = load_plane_tables(archive, palette);
    auto sky = Panorama::load(level.panorama_stream(), archive);
    TextureSlots textures(256);
    for (unsigned slot = 0; slot < textures.size(); ++slot)
        textures[slot] = library.read(level.library_offset(slot));
    return {std::move(level), std::move(palette), ShadeTables(archive),
            CameraProjection::load(archive), load_grid_slopes(archive), std::move(planes),
            std::move(textures), std::move(sky)};
}
}
