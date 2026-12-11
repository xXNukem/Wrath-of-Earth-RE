#include "render/level_assets.h"
#include "resources/hud_bank.h"
#include "resources/combat_lighting.h"
#include <map>

namespace woe {
namespace {
TextureSlots read_slots(TextureLibrary& library, const Level& next, const LevelAssets* previous = nullptr) {
    TextureSlots slots(256);
    std::map<std::uint32_t, const IndexedTexture*> blocks;
    if (previous) {
        for (unsigned i=0;i<previous->textures.size();++i)
            if (const auto offset=previous->level.library_offset(i); offset && previous->textures[i])
                blocks.emplace(*offset,&*previous->textures[i]);
    }
    for (unsigned i=0;i<slots.size();++i) {
        const auto offset=next.library_offset(i);
        if (!offset) continue;
        const auto existing=blocks.find(*offset);
        if (existing!=blocks.end()) slots[i]=*existing->second;
        else {
            slots[i]=library.read(offset);
            blocks.emplace(*offset,&*slots[i]);
        }
    }
    return slots;
}
}

LevelAssets::LevelAssets(const std::filesystem::path& directory, unsigned number, std::shared_ptr<ScenarioState> session, std::shared_ptr<const HudBank> bank, std::shared_ptr<CombatLighting> lighting)
    : archive_(directory/"WOE.RSC"), library_(directory/"WOE.LIB"),
      session_(session ? std::move(session) : std::make_shared<ScenarioState>()),
      lighting_(lighting ? std::move(lighting) : std::make_shared<CombatLighting>(directory)),
      actors(ActorCatalog::load(directory/"WOE.EXE")), level(load_level(number)),
      items(ItemCatalog::load(archive_,directory/"WOE.EXE")),
      commonBank(bank ? std::move(bank) : std::make_shared<HudBank>(HudBank::load(archive_))),
      palette(NormalPalette::load(archive_,directory/"WOE.EXE")), shade_tables(archive_),
      camera(CameraProjection::load(archive_)), slopes(load_grid_slopes(archive_)),
      planes(load_plane_tables(archive_,palette)), textures(read_slots(library_,level)),
      sky(Panorama::load(level.panorama_stream(),archive_)) {}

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
    for (unsigned i=0;i<lighting.colors().size();++i) {
        const auto& dac=lighting.colors()[i];
        const auto color=dac_pixel(dac);
        changed|=planes.colors[16+i]!=color;
        palette.dac[16+i]=dac;
        planes.colors[16+i]=color;
    }
    return changed;
}

LevelContents LevelAssets::prepare_level(unsigned number) {
    auto next=load_level(number);
    auto nextSky=sky.with_image(next.panorama_stream());
    auto nextTextures=read_slots(library_,next,this);
    return {std::move(next),std::move(nextTextures),std::move(nextSky)};
}

void LevelAssets::install(LevelContents&& next) noexcept {
    level=std::move(next.level);
    textures=std::move(next.textures);
    sky=std::move(next.sky);
}
}
