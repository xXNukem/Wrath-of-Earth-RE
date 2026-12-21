#include "render/level_assets.h"
#include "render/lighting/profile.h"
#include "render/lighting/scene.h"
#include "render/sprites/level_sprites.h"
#include "integration/play_trial.h"
#include "geometry/viewport.h"
#include "render/panels/level_panels.h"
#include "render/world_faces.h"
#include "resources/hud_bank.h"
#include "resources/level_data.h"
#include "resources/sprites.h"
#include "world/doors.h"

#include <vortex/core/animation.h>
#include <vortex/core/graphics/texture.h>
#include <vortex/core/math/constants.h>
#include <vortex/render/first_person/raycast/grid_traversal.h>
#include <vortex/world/provider.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace woe_source {
namespace {
namespace w = vortex::world;
using Palette = std::array<vortex::Rgb, 256>;
using Bindings = std::array<w::Id, 256>;

// Both the document and native trials use this material order. A trial
// only needs the binding table, never the expanded images or the grid.
template<class Publish>
Bindings textureBindings(const woe::LevelAssets& assets, Publish publish) {
    auto walls = woe::vdl::wall_bindings(assets);
    for (std::size_t slot = 0; slot < walls.size(); ++slot) {
        if (walls[slot]) publish(slot, walls[slot]);
        else walls[slot] = w::none;
    }
    return walls;
}

struct Tiles {
    Bindings planes{}, ceilings{}, walls{}, stipple{};
    std::array<Bindings, 4> bands{};

    Tiles(w::Level& level, const woe::LevelAssets& assets, const Palette& palette) {
        constexpr int width = woe::Panorama::stride;
        const auto& sky = assets.sky.pixels();
        const int rows = static_cast<int>(sky.size() / width);
        level.presentation.panorama = level.addMaterial("Panorama",
            vortex::expandIndexedTexture(sky.data(), width, rows, 1, width, width, rows, palette),
            {{"leadRows", woe::Panorama::lead_rows}, {"period", 512}});
        planes.fill(w::none);
        ceilings.fill(w::none);
        stipple.fill(w::none);
        for (auto& row : bands) row.fill(w::none);
        walls = textureBindings(assets, [&](std::size_t i, w::Id expected) {
            const auto* pixels = assets.textures[i]->indices.data();
            const auto label = std::to_string(i);
            planes.at(i) = level.addMaterial("Tile " + label,
                vortex::expandIndexedTexture(pixels, 64, 64, 1, 64, 64, 64, palette));
            // Ceiling and shaded wall zeroes reveal the panorama or geometry behind.
            ceilings.at(i) = level.addMaterial("Ceiling " + label, level.images.back().rgb);
            level.images.back().opacity.assign(pixels, pixels + 64 * 64);
            const auto& emission = assets.textures[i]->emission;
            level.images.back().emission = emission;
            std::vector<std::uint8_t> mask;
            const auto wall = level.addMaterial("Wall " + label,
                vortex::expandIndexedTexture(pixels, 64, 64, 64, 1, 64, 64, palette, &mask));
            if (wall != expected) throw std::logic_error("Wall binding order changed");
            level.images.back().opacity = std::move(mask);
            if (!emission.empty()) {
                const vortex::IndexedTextureSource source{emission.data(), emission.size(), 64, 64, 64, 1};
                source.expand(palette, 64, 64, &level.images.back().emission);
            }
        });
    }

    w::Id panel(w::Level& level, const woe::LevelAssets& assets, const Palette& palette, std::size_t i) {
        const auto slot = woe::panel_slot(assets, i);
        if (slot) return *slot < walls.size() ? walls[*slot] : w::none;
        const auto color = static_cast<std::uint8_t>(assets.level.panels().at(i).slot());
        auto& id = stipple[color];
        if (id == w::none) {
            id = level.addMaterial("Stipple " + std::to_string(color), {1, 1, {palette[color]}},
                                   {{"index", color}, {"stipple", 1}});
        }
        return id;
    }

    w::Id band(w::Level& level, const woe::LevelAssets& assets, const Palette& palette, unsigned block) {
        const auto slot = block / 4;
        const auto part = block % 4;
        if (slot >= assets.textures.size() || !assets.textures[slot]) return w::none;
        auto& id = bands[part].at(slot);
        if (id == w::none) {
            const auto* source = assets.textures[slot]->indices.data() + part * 1024;
            id = level.addMaterial("Band " + std::to_string(block),
                vortex::expandIndexedTexture(source, 64, 16, 16, 1, 64, 16, palette));
        }
        return id;
    }
};

void grid(w::Level& level, const woe::LevelAssets& assets, Tiles& tiles, const Palette& palette) {
    auto& grid = level.grid;
    grid.width = grid.height = 128;
    grid.secondaryHeights = vortex::VerticalRange{1, 1 + 16. / 64};
    grid.cells.resize(grid.width * grid.height);
    for (unsigned i = 0; i < 10; ++i)
        grid.channels.push_back({"A" + std::to_string(i), std::vector<std::uint8_t>(grid.cells.size())});
    const auto& native = assets.level;
    for (unsigned i = 0; i < grid.cells.size(); ++i) {
        auto& cell = grid.cells[i];
        for (unsigned j = 0; j < grid.channels.size(); ++j)
            grid.channels[j].samples[i] = native.attribute(i % 128, i / 128, j);
        const auto attribute = [&](unsigned j) { return grid.channels[j].samples[i]; };
        const auto kind = attribute(4);
        cell.shape = woe::footprint(kind);
        cell.space.floor = tiles.planes[attribute(1)];
        cell.space.ceiling = tiles.ceilings[attribute(2)];
        for (unsigned side = 0; side < 4; ++side) {
            if (cell.shape != vortex::CellShape::empty) {
                const auto slot = woe::primary_wall_slot(native, kind, attribute(3), woe::grid_faces[side]);
                if (slot >= 0 && unsigned(slot) < tiles.walls.size()) cell.walls[side] = tiles.walls[slot];
            }
            if (attribute(6) & 1) {
                const auto block = native.secondary_material(attribute(8), woe::face_offset(woe::grid_faces[side]));
                cell.secondary[side] = tiles.band(level, assets, palette, block);
                // The native transition exposes the strip on entry from open sky.
                if (!woe::exposed_band(native, i%128, i/128, side))
                    cell.secondaryMask &= ~(1u << side);
            }
        }
    }
}

w::Id sprites(w::Level& level, const Palette& palette, const std::vector<woe::Sprite>& bank) {
    const auto first = level.materials.size();
    for (const auto& sprite : bank) {
        level.addMaterial("Sprite " + std::to_string(level.materials.size()),
            vortex::expandIndexedTexture(sprite.data(), 64, 64, 1, 64, 64, 64, palette));
        level.materials.back().billboard = true;
        level.images.back().opacity.assign(sprite.begin(), sprite.end());
    }
    return first;
}

void objects(w::Level& level, const woe::LevelAssets& assets, const Palette& palette) {
    const auto& native = assets.level;
    const auto pose = native.start_pose();
    const auto direction = assets.camera.direction(pose.heading);
    auto& view = level.presentation;
    view.horizontalFov = 2*std::atan(.5*woe::scene_width/woe::scene_focal_pixels);
    view.period = 512;
    view.columns = woe::scene_width/2;
    view.rows = woe::scene_height/2;
    view.phase = (4095-int(pose.heading & 4095))/4096. +
                 std::atan2(direction.dy,direction.dx)/(2*vortex::math::pi);
    level.presentation.start = level.entities.size();
    level.entities.push_back({"Start", {pose.x / 65536., pose.y / 65536.}, 0,
                              std::atan2(direction.dy, direction.dx)});
    const auto base = sprites(level, palette, native.sprites());
    const auto common = sprites(level, palette, assets.commonBank->sprites);
    const auto& instances = native.instances();
    const auto position = [](const auto& obj) { return vortex::Point{obj.x() / 65536., obj.y() / 65536.}; };
    // Describe only deterministic cycles whose initial material has an
    // unambiguous meaning. Keep the original material and entity indices.
    // Preview uses the nominal IRQ interval. Gameplay consumes sampled ticks.
    std::set<w::Id> blocked;
    const auto publish=[&](w::Id first,unsigned count,unsigned phase) {
        const auto id=first+phase;
        if (count<=1 || phase>=count || first>=level.materials.size() ||
            count>level.materials.size()-first) {
            blocked.insert(id);
            return;
        }
        namespace a=vortex::animation;
        constexpr double rate=1193182./(4659.*woe::Level::animation_interval);
        const auto delay=a::interval(rate);
        std::vector<a::Frame> frames;
        frames.reserve(count);
        for (unsigned step=0;step<count;++step)
            frames.push_back({a::Id(first+a::tickFrame(step,count,1,phase)),delay});
        const auto found=level.animations.find(id);
        if (found==level.animations.end()) level.animations.emplace(id,a::Clip(std::move(frames)));
        else if (found->second.frames()!=frames) blocked.insert(id);
    };
    for (const auto& obj : instances.cells) {
        const auto image = base + obj.image();
        level.entities.push_back({"Placement", position(obj), 0, 0, w::none, image < common ? image : w::none,
            {{"base", obj.base()}, {"phase", obj.group()}, {"frames", obj.frame_count()}}});
        if (obj.animated() && !obj.random_frame()) publish(base+obj.base(),obj.frame_count(),obj.group());
        else blocked.insert(image);
        if (obj.animated())
            level.dynamics.push_back({"Animation", position(obj), 0, w::none, level.entities.size() - 1});
    }
    for (const auto& actor : instances.entities) {
        const auto frames = actor.current_frames();
        const auto image = base + frames.first + actor.group();
        blocked.insert(image);
        const double heading = (actor.orientation() + 2) * vortex::math::pi / 4;
        level.entities.push_back({"Actor", position(actor), 0, heading, w::none, image < common ? image : w::none,
            {{"base", actor.base()}, {"phase", actor.group()}, {"orientation", actor.orientation()},
             {"state", actor.state()}, {"flags", actor.flags()}, {"vitality", actor.vitality()},
             {"dispatch", actor.dispatch()}, {"carried", actor.carried_item()}}});
    }
    for (const auto& obj : instances.ground) {
        const auto& item = assets.items.items.at(obj.id());
        const auto image = common + item.spriteBase + item.initialPhase;
        publish(common+item.spriteBase,item.frameCount,item.initialPhase);
        level.entities.push_back({"Item", position(obj), 0, 0, w::none,
            image < level.materials.size() ? image : w::none, {{"item", obj.id()}}});
    }
    for (auto id:blocked) level.animations.erase(id);
}

class Source final : public w::LevelSource {
public:
    explicit Source(std::filesystem::path directory) : directory_(std::move(directory)) {}
    std::size_t count() const override { return woe::LevelData::level_count; }
    std::string title(w::Id index) const override { return "Level " + std::to_string(index); }
    w::LightProfile lighting() const override {
        return {"A0 driver shade selectors, A5 infrared. Trial uses fixed palette rows.",1,1,false,0};
    }
    std::filesystem::path prepare(w::Trial& trial) const override {
        if (trial.ordinal>=count()) throw std::out_of_range("Unknown level");
        auto assets=woe::LevelAssets::load(directory_,unsigned(trial.ordinal));
        const auto walls=textureBindings(assets, [](std::size_t, w::Id) {});
        auto edits=trial.changes;
        for (auto& e:edits) if (e.kind==w::Change::surface) {
            if (e.values[0]) throw std::invalid_argument("Use A3 for cell appearance");
            const auto slot=std::find(walls.begin(),walls.end(),e.slot);
            if (e.slot==w::none || slot==walls.end()) throw std::invalid_argument("Select a wall texture");
            e.slot=static_cast<std::size_t>(slot-walls.begin());
        }
        trial.changes.swap(edits);
        try {
            woe::apply_trial(assets,trial);
        } catch (...) {
            trial.changes.swap(edits);
            throw;
        }
        return std::filesystem::u8path(VORTEX_GAME_EXECUTABLE);
    }
    w::Level read(w::Id index) const override {
        if (index >= count()) throw std::out_of_range("Unknown level");
        const auto assets = woe::LevelAssets::load(directory_, static_cast<unsigned>(index));
        w::Level level;
        level.name = title(index);
        level.properties = {{"coordinateScale", 65536}, {"ceilingKey", 0}, {"fillIndex", 255}};
        Palette palette{};
        for (unsigned i = 0; i < palette.size(); ++i) {
            const auto color = assets.palette.rgb8(static_cast<std::uint8_t>(i));
            palette[i] = {color[0], color[1], color[2]};
        }
        Tiles tiles(level, assets, palette);
        grid(level, assets, tiles, palette);
        const auto& panels = assets.level.panels();
        for (std::size_t i = 0; i < panels.size(); ++i) {
            const auto& panel = panels[i];
            const auto frame = woe::panel_cell(panel);
            const auto pose = assets.level.doors.pose(i);
            const auto slot = panel.slot();
            const auto material = tiles.panel(level, assets, palette, i);
            level.boundaries.push_back({frame.frame(), material, material, w::none, w::none, bool(pose),
                {{"slot", slot}, {"flags", panel.raw[3]}, {"link", panel.raw[6]}, {"state", panel.raw[8]}}});
            level.boundaries.back().obstructed = !pose || pose->travel < 32;
            level.dynamics.push_back({pose ? "Door" : "Panel", frame.center(), pose ? pose->travel / 32. : 0, i});
            if (pose) {
                auto& item = level.dynamics.back();
                auto& mechanism = item.door.emplace();
                mechanism.frame = frame.frame();
                mechanism.top = level.presentation.wallHeight;
                mechanism.motion = frame.fullOffset.y ? w::Motion::splitVertical : w::Motion::splitHorizontal;
                if ((panel.raw[3]&63) == 4) {
                    mechanism.motion = w::Motion::sequence;
                    for (unsigned step = 0; step < 8; ++step) {
                        const auto frameSlot = slot+step;
                        // The source slot bank can end during a sequence.
                        // Publish only resident art and keep the native slot and timing below.
                        if (frameSlot >= tiles.walls.size() || tiles.walls[frameSlot] == w::none) break;
                        item.frames.push_back(tiles.walls[frameSlot]);
                    }
                }
                auto& drive = mechanism.drive;
                drive.group = assets.level.doors.openings().at(i).leaves.front()+1;
                drive.automatic = true;
                // Eight nominal samples of 30 PIT ticks. Gameplay samples the
                // original wrapping byte counter and discards the overshoot.
                constexpr double sampleSeconds = 30. * 4659 / 1193182;
                drive.openingRate = drive.closingRate = 1 / (8 * sampleSeconds);
                drive.wait = sampleSeconds;
                drive.locked = !assets.level.doors.permitted(i);
                drive.radius = 1.5;
                drive.initial = item.fraction;
                if (pose->travel) drive.state = pose->closing ? w::Phase::closing :
                    pose->passable ? w::Phase::open : w::Phase::opening;
                item.properties = {{"mode",panel.raw[3]&15},{"head",std::int64_t(drive.group-1)},
                                   {"previous",panel.raw[7]},{"phaseStep",4},{"phasePeak",32},
                                   {"openCue",assets.level.door_sound(i,false)},
                                   {"closeCue",assets.level.door_sound(i,true)}};
                if (mechanism.motion == w::Motion::sequence) {
                    item.properties.push_back({"firstSlot",slot});
                    item.properties.push_back({"availableFrames",std::int64_t(item.frames.size())});
                }
            }
        }
        const auto firstSprite = level.images.size();
        objects(level, assets, palette);
        const woe::LevelSprites sprites(assets.level, assets.commonBank->sprites);
        woe::vdl::Scene scene(assets, sprites.bank());
        level.lighting = scene.publish();
        const auto& masks = scene.sprite_masks();
        for (std::size_t i = 0; i < masks.size(); ++i)
            level.images.at(firstSprite + i).emission = masks[i];
        return level;
    }

private:
    std::filesystem::path directory_;
};
}

std::unique_ptr<vortex::world::LevelSource> open(const std::filesystem::path& directory) {
    return std::make_unique<Source>(directory);
}
}
