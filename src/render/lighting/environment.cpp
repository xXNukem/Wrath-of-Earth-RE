#include "render/lighting/scene.h"
#include "render/level_assets.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace woe::vdl {
namespace {
using vortex::lighting::Color;
struct Climate {
    Color room, sky;
    vortex::lighting::Vector incidence{};
    double exteriorResponse = 1.;
};
// RGB headroom at the brightest DOS reference row. A black horizon
// provides no sky fill, even where individual ceiling slots are absent.
constexpr std::array<Climate, 12> climates{{{{.111f, .132f, .155f}, {.34f, .19f, .104f}, {.55, -.33, 0}},
                                            {{.147f, .112f, .084f}, {}},
                                            {{.099f, .125f, .142f}, {.31f, .181f, .115f}, {.48, -.36, 0}},
                                            {{.105f, .141f, .162f}, {.30f, .185f, .117f}, {.45, -.29, 0}},
                                            {{.093f, .122f, .16f}, {.052f, .082f, .197f}, {}, .61},
                                            {{.105f, .146f, .158f}, {.115f, .175f, .29f}},
                                            {{.14f, .104f, .096f}, {}},
                                            {{.097f, .145f, .18f}, {.075f, .117f, .18f}},
                                            {{.128f, .15f, .158f}, {.197f, .279f, .34f}, {-.46, .22, 0}},
                                            {{.133f, .092f, .152f}, {}},
                                            {{.129f, .141f, .151f}, {.221f, .293f, .35f}, {-.32, .38, 0}},
                                            {{.142f, .081f, .131f}, {.245f, .118f, .219f}}}};
}

void Scene::calibrate() {
    const auto& tables = assets_.shade_tables;
    std::array<double, 16> luma{};
    for (unsigned row = 0; row < 16; ++row)
        for (unsigned j = 28; j < 255; ++j) {
            const auto rgb = assets_.palette.rgb8(tables.translate(row, j));
            luma[row] += .2126 * rgb[0] + .7152 * rgb[1] + .0722 * rgb[2];
        }
    for (unsigned i = 0; i < 32; ++i) {
        // Close metalwork can remain bright even for selectors 13..15.
        // Measure both authored responses before the common distance curve.
        const auto room = luma[tables.wall_table(i, 40).value_or(15)];
        const auto near = luma[tables.wall_table(i, 127).value_or(15)];
        const auto response = .45 * room + .55 * near;
        strength_[i] = std::clamp((response - luma[15]) / std::max(1., luma[0] - luma[15]), 0., 1.);
    }
}

bool Scene::environment(const TextureSlots& textures, bool refresh) {
    auto& grid = environment_;
    const auto& level = assets_.level;
    const auto profile = climates.at(level.number());
    const bool all = refresh || ambient_ != level.ambient_revision();
    const auto update = [&](unsigned i) {
        const auto selector = level.ambient_light(i % 128, i / 128);
        // The field replaces the cell's indexed shade. A gain of 128/255
        // reproduces the distance-shaded material before local lights.
        const auto room = Color{.503f,.503f,.503f} + profile.room * .87;
        // Outer Settlement uses a dark blue distance ramp for the open ice.
        // Calibrate the exposed probes only, keeping the interior profile.
        const auto exterior = grid.cells[i].exposure;
        const double response = 1. + exterior * (profile.exteriorResponse - 1.);
        const auto color = diagnostics_.ambient ? room * (strength_[selector] * response) : Color{};
        auto& current = grid.cells[i].ambient;
        const bool changed = !(color == current);
        current = color;
        return changed;
    };
    bool changed = refresh;
    if (all) {
        grid.width = grid.height = 128;
        grid.cells.resize(cells_.size());
        grid.sky = diagnostics_.sky ? profile.sky : Color{};
        grid.incidence = profile.incidence;
        grid.bounce = .24;
        grid.occlusion = .54;
        programs_.clear();
        std::array<Color, 256> albedo{};
        std::array<float, 256> overhead{};
        for (unsigned slot = 0; slot < textures.size(); ++slot)
            if (textures[slot]) {
                auto& average = albedo.at(slot);
                const auto resource = block(slot);
                // Verified open grilles, rotor apertures, eroded roof edges
                // and translucent foliage in the ceiling bank.
                if (resource == 2 || resource == 502 || (resource >= 371 && resource <= 374) ||
                    (resource >= 768 && resource <= 780) || resource == 1122 || resource == 1273 ||
                    (resource >= 1351 && resource <= 1354)) {
                    const auto& pixels = textures[slot]->indices;
                    overhead[slot] = float(std::count(pixels.begin(), pixels.end(), 0)) / 4096;
                }
                for (auto index : textures[slot]->indices) {
                    const auto rgb = assets_.palette.rgb8(index);
                    average = average + Color{float(rgb[0]), float(rgb[1]), float(rgb[2])};
                }
                average = (average * (1. / (4096 * 255)) + Color{.22f, .22f, .22f}).saturated();
            }
        for (unsigned i = 0; i < cells_.size(); ++i) {
            auto& c = grid.cells[i];
            c.enabled = bool(cells_[i].floor);
            if (!c.enabled) {
                c = {};
                continue;
            }
            const int x = i % 128, y = i / 128;
            if (level.attribute(x, y, 0) >= 32) programs_.push_back(i);
            c.reflectance = albedo.at(level.attribute(x, y, 1));
            c.exposure = overhead.at(level.attribute(x, y, 2));
            if (!level.attribute(x, y, 2) && !cells_[i].inset) {
                unsigned connected = 0;
                for (int j : {int(i) - 128, int(i) + 128, int(i) - 1, int(i) + 1})
                    if (unsigned(j) < cells_.size() && std::abs(j % 128 - x) <= 1 && cells_[j].floor &&
                        !level.attribute(j % 128, j / 128, 2))
                        ++connected;
                c.exposure = connected ? 1.f : .33f;
            }
            changed |= update(i);
        }
    } else
        for (auto i : programs_)
            changed |= update(i);
    if (changed) ++grid.revision;
    return changed;
}

void Scene::apertures() {
    const auto& g = environment_;
    if (g.sky == Color{}) return;
    constexpr int dx[]{-1, 1, 0, 0}, dy[]{0, 0, -1, 1};
    for (auto i : ceilings_) {
        if (g.cells[i].exposure != 1) continue;
        const int x = i % 128, y = i / 128;
        for (unsigned k = 0; k < 4; ++k) {
            const int nx = x + dx[k], ny = y + dy[k];
            if (unsigned(nx) >= 128 || unsigned(ny) >= 128) continue;
            const auto& next = g.cells[ny * 128 + nx];
            if (!next.enabled || next.exposure || cells_[ny * 128 + nx].inset) continue;
            // Narrow strips of roof between opposed openings receive both
            // sky edges. Give each side a shorter, softer pool of light.
            const int ax = nx + dx[k], ay = ny + dy[k];
            const bool canopy = unsigned(ax) < 128 && unsigned(ay) < 128 &&
                                g.cells[ay * 128 + ax].exposure == 1;
            const Fixture portal{"skylight", g.sky, canopy ? 1.8 : 2.52, canopy ? .47 : 1.03};
            add({"skylight", "Aperture", 0, i * 4 + k, false, false}, portal,
                {x + .5 + .31 * dx[k], y + .5 + .31 * dy[k], .59}, std::atan2(dy[k], dx[k]));
        }
    }
}
}
