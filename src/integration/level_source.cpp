#include "render/level_assets.h"
#include "render/panels/level_panels.h"
#include "render/walls/primary_walls.h"
#include "resources/hud_bank.h"
#include "resources/level_data.h"
#include "resources/sprites.h"
#include "world/doors.h"

#include <vortex/core/graphics/texture.h>
#include <vortex/core/math/constants.h>
#include <vortex/render/first_person/raycast/grid_traversal.h>
#include <vortex/world/provider.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace woe_source {
namespace {
namespace w = vortex::world;
using Palette = std::array<vortex::Rgb, 256>;
using Bindings = std::array<w::Id, 256>;

struct Tiles {
    Bindings planes{}, ceilings{}, walls{}, stipple{};
    std::array<Bindings, 4> bands{};

    Tiles(w::Level& level, const woe::LevelAssets& assets, const Palette& palette) {
        constexpr int width = woe::Panorama::stride;
        const auto& sky = assets.sky.pixels();
        const int rows = static_cast<int>(sky.size() / width);
        level.addMaterial("Panorama",
            vortex::expandIndexedTexture(sky.data(), width, rows, 1, width, width, rows, palette),
            {{"leadRows", woe::Panorama::lead_rows}, {"period", 512}});
        planes.fill(w::none);
        ceilings.fill(w::none);
        stipple.fill(w::none);
        walls.fill(w::none);
        for (auto& row : bands) row.fill(w::none);
        for (std::size_t i = 0; i < assets.textures.size(); ++i) {
            if (!assets.textures[i]) continue;
            const auto* pixels = assets.textures[i]->indices.data();
            const auto label = std::to_string(i);
            planes.at(i) = level.addMaterial("Tile " + label,
                vortex::expandIndexedTexture(pixels, 64, 64, 1, 64, 64, 64, palette));
            // Ceiling and shaded wall zeroes reveal the panorama or geometry behind.
            ceilings.at(i) = level.addMaterial("Ceiling " + label, level.images.back().rgb);
            level.images.back().opacity.assign(pixels, pixels + 64 * 64);
            std::vector<std::uint8_t> mask;
            walls.at(i) = level.addMaterial("Wall " + label,
                vortex::expandIndexedTexture(pixels, 64, 64, 64, 1, 64, 64, palette, &mask));
            level.images.back().opacity = std::move(mask);
        }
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
    grid.cells.resize(grid.width * grid.height);
    for (unsigned i = 0; i < 10; ++i)
        grid.channels.push_back({"A" + std::to_string(i), std::vector<std::uint8_t>(grid.cells.size())});
    const auto& native = assets.level;
    constexpr unsigned faces[]{vortex::gridMinY, vortex::gridMinX, vortex::gridMaxY, vortex::gridMaxX};
    for (unsigned i = 0; i < grid.cells.size(); ++i) {
        auto& cell = grid.cells[i];
        for (unsigned j = 0; j < grid.channels.size(); ++j)
            grid.channels[j].samples[i] = native.attribute(i % 128, i / 128, j);
        const auto attribute = [&](unsigned j) { return grid.channels[j].samples[i]; };
        const auto kind = attribute(4);
        const auto shape = woe::cell_shape(kind);
        if (shape) cell.shape = *shape == vortex::first_person::GridCellShape::full
                                   ? vortex::CellShape::full : vortex::CellShape::inset;
        cell.space.floor = tiles.planes[attribute(1)];
        cell.space.ceiling = tiles.ceilings[attribute(2)];
        for (unsigned side = 0; side < 4; ++side) {
            if (shape) {
                const auto slot = woe::primary_wall_slot(native, kind, attribute(3), faces[side]);
                if (slot >= 0 && unsigned(slot) < tiles.walls.size()) cell.walls[side] = tiles.walls[slot];
            }
            if (attribute(6) & 1) {
                const auto block = native.secondary_material(attribute(8), woe::face_offset(faces[side]));
                cell.secondary[side] = tiles.band(level, assets, palette, block);
            }
        }
    }
}

w::Id sprites(w::Level& level, const Palette& palette, const std::vector<woe::Sprite>& bank) {
    const auto first = level.materials.size();
    for (const auto& sprite : bank) {
        level.addMaterial("Sprite " + std::to_string(level.materials.size()),
            vortex::expandIndexedTexture(sprite.data(), 64, 64, 1, 64, 64, 64, palette));
        level.images.back().opacity.assign(sprite.begin(), sprite.end());
    }
    return first;
}

void objects(w::Level& level, const woe::LevelAssets& assets, const Palette& palette) {
    const auto& native = assets.level;
    const auto pose = native.start_pose();
    const auto direction = assets.camera.direction(pose.heading);
    level.entities.push_back({"Start", {pose.x / 65536., pose.y / 65536.}, 0,
                              std::atan2(direction.dy, direction.dx)});
    const auto base = sprites(level, palette, native.sprites());
    const auto common = sprites(level, palette, assets.commonBank->sprites);
    const auto& instances = native.instances();
    const auto position = [](const auto& obj) { return vortex::Point{obj.x() / 65536., obj.y() / 65536.}; };
    for (const auto& obj : instances.cells) {
        const auto image = base + obj.image();
        level.entities.push_back({"Placement", position(obj), 0, 0, w::none, image < common ? image : w::none,
            {{"base", obj.base()}, {"phase", obj.group()}, {"frames", obj.frame_count()}}});
        if (obj.animated())
            level.dynamics.push_back({"Animation", position(obj), 0, w::none, level.entities.size() - 1});
    }
    for (const auto& actor : instances.entities) {
        const auto frames = actor.current_frames();
        const auto image = base + frames.first + actor.group();
        const double heading = (actor.orientation() + 2) * vortex::math::pi / 4;
        level.entities.push_back({"Actor", position(actor), 0, heading, w::none, image < common ? image : w::none,
            {{"base", actor.base()}, {"phase", actor.group()}, {"orientation", actor.orientation()},
             {"state", actor.state()}, {"flags", actor.flags()}, {"vitality", actor.vitality()},
             {"dispatch", actor.dispatch()}, {"carried", actor.carried_item()}}});
    }
    for (const auto& obj : instances.ground) {
        const auto& item = assets.items.items.at(obj.id());
        const auto image = common + item.spriteBase + item.initialPhase;
        level.entities.push_back({"Item", position(obj), 0, 0, w::none,
            image < level.materials.size() ? image : w::none, {{"item", obj.id()}}});
    }
}

class Source final : public w::LevelSource {
public:
    explicit Source(std::filesystem::path directory) : directory_(std::move(directory)) {}
    std::size_t count() const override { return woe::LevelData::level_count; }
    w::Level read(w::Id index) const override {
        if (index >= count()) throw std::out_of_range("Unknown level");
        const auto assets = woe::LevelAssets::load(directory_, static_cast<unsigned>(index));
        w::Level level;
        level.name = "Level " + std::to_string(index);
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
            level.dynamics.push_back({pose ? "Door" : "Panel", frame.center(), pose ? pose->travel / 32. : 0, i});
        }
        objects(level, assets, palette);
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
