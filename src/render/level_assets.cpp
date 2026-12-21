#include "render/level_assets.h"
#include "render/lighting/catalog.h"
#include "resources/hud_bank.h"
#include "resources/combat_lighting.h"
#include <vortex/core/graphics/texture_bank.h>
#include <vortex/core/graphics/indexed_palette.h>

#include <filesystem>
#include <memory>
#include <utility>

namespace woe {
namespace {
TextureSlots read_slots(TextureLibrary& library, const Level& next, const NormalPalette& palette,
                        const LevelAssets* previous = nullptr) {
    return vortex::prepareTextureSlots<IndexedTexture>(
        256, [&](unsigned i, bool old) { return (old ? previous->level : next).library_offset(i); },
        [&](auto offset) {
            auto texture = library.read(offset);
            if (texture) vdl::mask(*texture, offset / 4096, palette);
            return texture;
        },
        previous ? &previous->textures : nullptr);
}
}

LevelAssets::LevelAssets(const std::filesystem::path& directory, unsigned number,
                         std::shared_ptr<ScenarioState> session, std::shared_ptr<const HudBank> bank,
                         std::shared_ptr<CombatLighting> lighting)
    : directory_(directory), archive_(directory / "WOE.RSC"), library_(directory / "WOE.LIB"),
      session_(session ? std::move(session) : std::make_shared<ScenarioState>()),
      lighting_(lighting ? std::move(lighting) : std::make_shared<CombatLighting>(directory)),
      actors(ActorCatalog::load(directory / "WOE.EXE")), level(load_level(number)),
      items(ItemCatalog::load(archive_, directory / "WOE.EXE")),
      commonBank(bank ? std::move(bank) : std::make_shared<HudBank>(HudBank::load(archive_))),
      palette(NormalPalette::load(archive_, directory / "WOE.EXE")), shade_tables(archive_),
      camera(CameraProjection::load(archive_)), slopes(load_grid_slopes(archive_)),
      planes(load_plane_tables(archive_, palette)), textures(read_slots(library_, level, palette)),
      sky(Panorama::load(level.panorama_stream(), archive_)) {}

LevelAssets LevelAssets::load(const std::filesystem::path& directory, unsigned number, std::shared_ptr<ScenarioState> session, std::shared_ptr<const HudBank> bank, std::shared_ptr<CombatLighting> lighting) {
    return LevelAssets(directory,number,std::move(session),std::move(bank),std::move(lighting));
}

Level LevelAssets::load_level(unsigned number) {
    auto next=Level::load(archive_,number,library_.size(),session_);
    next.bind_lighting(lighting_);
    for (const auto& actor : next.instances().entities)
        actors.profile(number,actor.base());
    return next;
}

bool LevelAssets::set_flash(const Rgb& dac) {
    if (palette.dac[0]==dac) return false;
    palette.dac[0]=dac;
    planes.colors[0]=dac_pixel(dac);
    return true;
}

bool LevelAssets::apply_palette(const CombatLighting& lighting,const Rgb& flash) {
    bool changed=set_flash(flash);
    if (!lighting.has_colors()) return changed;
    return vortex::palette::update(planes.colors,16,lighting.colors().size(),
        vortex::ChannelEncoding::upperSixBits,[&](auto index){return lighting.colors()[index-16];},
        &palette.dac) || changed;
}

LevelContents LevelAssets::prepare_level(unsigned number) {
    auto next=load_level(number);
    const auto nextSky=sky.with_image(next.panorama_stream());
    auto nextTextures = read_slots(library_, next, palette, this);
    return {std::move(next), std::move(nextTextures), nextSky};
}

void LevelAssets::install(LevelContents&& next) noexcept {
    level=std::move(next.level);
    textures=std::move(next.textures);
    sky = next.sky;
}
}
