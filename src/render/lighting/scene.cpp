#include "render/lighting/scene.h"

#include "render/level_assets.h"
#include "render/panels/level_panels.h"
#include "render/world_faces.h"
#include "resources/hud_bank.h"
#include "world/doors.h"
#include "world/combat_lights.h"

#include <vortex/core/geometry/cell.h>
#include <vortex/core/geometry/spatial.h>
#include <vortex/core/graphics/texture.h>
#include <vortex/render/first_person/sprites/indexed_billboards.h>
#include <vortex/render/lighting.h>

#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <optional>
#include <utility>
#include <vector>

namespace woe::vdl {
namespace {
using namespace vortex;
using namespace vortex::perspective;
constexpr Tile opaque{0xffffffffu};
constexpr double clearance = .045;
constexpr auto full = CellShape::full;

Quad vertical(Segment edge, Tile tile, double top = 1, double bottom = 0, double inset = 0) {
    const auto a = edge.a, b = edge.b;
    return {{{{spatial::at(a, top), 1 - inset, 0},
              {spatial::at(b, top), inset, 0},
              {spatial::at(b, bottom), inset, 1},
              {spatial::at(a, bottom), 1 - inset, 1}}},
            tile};
}

Quad horizontal(double x, double y, double z) {
    const double step = z == 1 ? -1 : 1;
    if (z == 1) ++y;
    const double v = z == 1 ? 1 : 0;
    return {{{{{x, y, z}, 0, v},
              {{x + 1, y, z}, 1, v},
              {{x + 1, y + step, z}, 1, 1 - v},
              {{x, y + step, z}, 0, 1 - v}}},
            opaque};
}

Vector normal(Segment edge) {
    return spatial::unit({edge.a.y - edge.b.y, edge.b.x - edge.a.x, 0});
}

// The native column origin runs from B towards A for the four grid faces.
Vector center(Segment edge, Fixture fixture) {
    return spatial::at(edge.b, 1 - fixture.v) * (1 - fixture.u) +
           spatial::at(edge.a, 1 - fixture.v) * fixture.u;
}

unsigned face_index(unsigned face) {
    return face == gridMinY ? 0 : face == gridMinX ? 1 : face == gridMaxY ? 2 : 3;
}

double energy(const Fixture& fixture, const sprites::Image& frame) {
    unsigned area = 0;
    for (auto index : frame.indices)
        area += index != 0;
    return fixture.power * (.78 + .35 * area / (area + 650.));
}
}

Scene::Scene(const LevelAssets& assets, const vortex::sprites::Bank& bank)
    : assets_(assets), cells_(128 * 128),
      spriteTypes_(bank.images.size() - assets.commonBank->sprites.size()) {
    calibrate();
    spriteMasks_.resize(spriteTypes_.size());
    for (unsigned i = 0; i < spriteTypes_.size(); ++i) {
        auto& fixture = spriteTypes_[i];
        fixture = decoration(bank.images[i].indices);
        if (fixture) {
            fixture->power = energy(*fixture, bank.images[i]);
            for (auto index : bank.images[i].indices) {
                const auto c = assets.palette.rgb8(index);
                spriteMasks_[i].push_back(index && std::max({c[0], c[1], c[2]}) >= 190);
            }
        }
    }
}

unsigned Scene::block(unsigned slot) const {
    return slot < 256 ? assets_.level.library_offset(slot).value_or(UINT32_MAX) / 4096 : UINT32_MAX;
}

void Scene::add(Source source, Fixture fixture, Vector origin, double yaw) {
    const bool daylight = source.family[0] == 'A' || source.family[0] == 'V';
    if (!(daylight ? diagnostics_.sky : diagnostics_.fixtures)) return;
    Light light;
    const auto family = source.family[0]; // C(eiling), W(all), S(prite), P(anel)
    light.id =
        (std::uint64_t(assets_.level.number() + 1) << 48) | (std::uint64_t(family) << 32) | source.instance;
    light.position = origin;
    light.color = fixture.color;
    light.intensity =
        fixture.power * (daylight ? 1 : level_gain(assets_.level.number())) * diagnostics_.intensity;
    light.radius = fixture.radius * diagnostics_.radius;
    light.shadows = diagnostics_.shadows;
    light.width = light.height = 0;
    light.falloff = 1.65;
    light.yaw = yaw;
    if (daylight) {
        light.shape = vortex::lighting::Shape::Rectangle;
        light.width = .78;
        light.height = family == 'V' ? .4 : .65;
        light.softness = family == 'V' ? .6 : 0.;
        light.side = .7;
        light.power = 1;
        light.falloff = 1.35;
    }
    const auto x = int(origin.x), y = int(origin.y);
    // The fullbright projectile stencil must never switch a fixture on.
    if (source.followsCell && unsigned(x) < 128 && unsigned(y) < 128) {
        const auto& level = assets_.level;
        const auto raw = level.attribute(x, y, 0);
        const auto selector = level.ambient_light(x, y);
        drives_.push_back(
            {unsigned(lights_.size()), unsigned(x), unsigned(y), light.intensity, selector, raw >= 32});
        light.intensity *= strength_[selector];
    }
    if (profile_) {
        const double scale = profile_->apply(light);
        if (!drives_.empty() && drives_.back().light == lights_.size()) drives_.back().nominal *= scale;
    }
    sources_.push_back(source);
    lights_.push_back(std::move(light));
}

void Scene::build(const TextureSlots& textures) {
    const auto& level = assets_.level;
    fixed_.clear();
    walls_.clear();
    ceilings_.clear();
    atlas_.rgba.clear();
    // Scripts can replace any panel slot without a geometry change.
    tiles_.fill(opaque);
    roofs_.fill(opaque);
    for (unsigned slot = 0; slot < textures.size(); ++slot) {
        if (!textures[slot]) continue;
        const auto& indices = textures[slot]->indices;
        if (std::find(indices.begin(), indices.end(), 0) == indices.end()) continue;
        std::vector<std::uint8_t> mask;
        auto image = vortex::expandIndexedTexture(indices.data(), 64, 64, 64, 1, 64, 64, palette_, &mask);
        tiles_.at(slot) = atlas_.append(image, mask);
        image = vortex::expandIndexedTexture(indices.data(), 64, 64, 1, 64, 64, 64, palette_, &mask);
        roofs_.at(slot) = atlas_.append(image, mask);
    }
    for (unsigned i = 0; i < cells_.size(); ++i) {
        auto& cell = cells_[i];
        cell = {};
        const int x = i % 128, y = i / 128;
        const auto attr = [&](unsigned n) {
            return level.attribute(x, y, n);
        };
        const auto shape = footprint(attr(4));
        cell.inset = shape == vortex::CellShape::inset;
        if (shape != full) {
            fixed_.push_back(horizontal(x, y, 0));
            cell.floor = fixed_.size();
            fixed_.push_back(horizontal(x, y, 1));
            cell.ceiling = fixed_.size();
            if (!cell.inset) ceilings_.push_back(i);
        }
        const vortex::Point origin{double(x), double(y)};
        vortex::visitCellBoundary(shape, origin, [&](auto edge, auto which) {
            const auto side = unsigned(which);
            const auto n = normal(edge);
            const int nx = x + int(n.x), ny = y + int(n.y);
            if (!cell.inset &&
                (nx < 0 || ny < 0 || nx >= 128 || ny >= 128 || footprint(level.attribute(nx, ny, 4)) == full))
                return;
            walls_.push_back({i, side, unsigned(fixed_.size()), edge});
            fixed_.push_back(vertical(edge, opaque, 1, 0, cell.inset ? .25 : 0));
            cell.walls[side] = fixed_.size();
        });
        if (attr(6) & 1)
            vortex::visitCellBoundary(full, origin, [&](auto edge, auto which) {
                const auto side = unsigned(which);
                if (!exposed_band(level, x, y, side)) return;
                fixed_.push_back(vertical(edge, opaque, 1.25, 1));
                cell.bands[side] = fixed_.size();
            });
    }
    // A fully open leaf keeps a transparent texel and a stable face identity.
    clearTile_ = {static_cast<unsigned>(atlas_.rgba.size()), 1, 1};
    atlas_.rgba.push_back(0);
    roofs_[0] = clearTile_;
    fixedAtlas_ = atlas_.rgba.size();
    panelState_.assign(level.panels().size(), UINT32_MAX);
    layout_ = level.geometry_revision();
    ++geometry_;
}

void Scene::fixtures() {
    const auto& level = assets_.level;
    lights_.clear();
    sources_.clear();
    animations_.clear();
    drives_.clear();
    const auto& objects = level.instances().cells;
    std::bitset<128 * 128> fixtures;
    for (unsigned i = 0; diagnostics_.fixtures && i < objects.size(); ++i) {
        const auto& obj = objects[i];
        const auto image = obj.image();
        if (image >= spriteTypes_.size() || obj.raw[0] >= 128 || obj.raw[1] >= 128 ||
            cell_shape(level.attribute(obj.raw[0], obj.raw[1], 4)))
            continue;
        auto fixture = spriteTypes_[image];
        if (!fixture && obj.animated()) {
            // Reserve the same source identity even when the sequence starts dark.
            for (unsigned j = obj.base(); j < obj.base() + obj.frame_count() && j < spriteTypes_.size(); ++j)
                if (spriteTypes_[j]) {
                    fixture = spriteTypes_[j];
                    fixture->power = 0;
                    break;
                }
        }
        if (!fixture) continue;
        // Mining props can have duplicate records at the same centre.
        const unsigned location = obj.raw[1] * 128 + obj.raw[0];
        if (fixtures.test(location)) continue;
        fixtures.set(location);
        auto f = *fixture;
        if (obj.animated()) {
            animations_.push_back({i, unsigned(lights_.size()), image});
        }
        // A static lamp can blink via A0 alone, e.g. Outer Settlement selector 42.
        // Animated decorations already take their energy from the active frame.
        add({f.type, "Sprite", image, i, obj.animated(), f.cellPoweredSprite && !obj.animated()}, f,
            {obj.x() / 65536., obj.y() / 65536., 1 - f.v});
    }
    // Keep a stable receiver above the cell. Only actual roof texels occlude
    // incident light crossing the ceiling plane on its way to a high band.
    for (unsigned i = 0; i < cells_.size(); ++i)
        if (cells_[i].ceiling) {
            auto& current = fixed_[cells_[i].ceiling - 1].tile;
            const auto roof = roofs_[level.attribute(i % 128, i / 128, 2)];
            if (current.start != roof.start || current.width != roof.width) {
                current = roof;
                ++geometry_;
            }
        }
    for (auto i : ceilings_) {
        const auto x = i % 128, y = i / 128;
        const auto resource = block(level.attribute(x, y, 2));
        // A circular ceiling halo above a standing lamp is the same fixture.
        if (resource == 121 && fixtures.test(i)) continue;
        if (auto f = ceiling(resource))
            add({f->type, "Ceiling", resource, i, false}, *f, {x + f->u, y + f->v, 1 - clearance});
    }
    for (const auto& face : walls_) {
        const int x = face.cell % 128, y = face.cell / 128;
        const unsigned slot = primary_wall_slot(level, level.attribute(x, y, 4), level.attribute(x, y, 3),
                                                grid_faces[face.side]);
        auto& current = fixed_[face.index].tile;
        const auto mask = slot < tiles_.size() && tiles_[slot].width ? tiles_[slot] : opaque;
        if (current.start != mask.start || current.width != mask.width) {
            current = mask;
            ++geometry_;
        }
        const auto resource = block(slot);
        if (resource >= 871 && resource <= 873 && (level.number() == 5 || level.number() == 7)) {
            const auto n = normal(face.edge);
            const Fixture window{"viewport", {.35f, .64f, 1}, 2.9, .45, .5, .44};
            add({"viewport", "Viewport", resource, 4 * face.cell + face.side, false, false}, window,
                center(face.edge, window) + n * clearance, std::atan2(n.y, n.x));
        } else if (auto f = wall(resource)) {
            const auto n = normal(face.edge);
            add({f->type, "Wall", resource, 4 * face.cell + face.side, false}, *f,
                center(face.edge, *f) + n * clearance, std::atan2(n.y, n.x));
        }
    }
    apertures();
    fixedLights_ = lights_.size();
    fixedDrives_ = drives_.size();
    materials_ = level.material_revision();
}

void Scene::panels(const TextureSlots& textures) {
    const auto& level = assets_.level;
    moving_.clear();
    atlas_.rgba.resize(fixedAtlas_);
    lights_.resize(fixedLights_);
    drives_.resize(fixedDrives_);
    sources_.resize(fixedLights_);
    panelFace_.assign(level.panels().size(), 0);
    vortex::sprites::Image image;
    for (unsigned i = 0; i < level.panels().size(); ++i) {
        const auto& record = level.panels()[i];
        const auto pose = level.doors.pose(i);
        const auto slot = panel_slot(assets_, i);
        if (!slot || *slot >= textures.size() || !textures[*slot]) continue;
        const bool hidden = pose ? pose->passable : bool(record.raw[8] & 0x20);
        const auto cell = panel_cell(record);
        const auto edge = cell.frame();
        auto tile = hidden ? clearTile_ : tiles_[*slot];
        if (!hidden && pose && pose->travel) {
            vortex::sprites::sampleOpeningImage(image, textures[*slot]->indices.data(), palette_, *pose,
                                                true);
            tile = atlas_.append(image.texture, image.indices);
        }
        // The projected panel's texture U runs from B to A on both sides.
        moving_.push_back(vertical(edge, tile));
        panelFace_[i] = fixed_.size() + moving_.size();
        auto back = vertical({edge.b, edge.a}, tile);
        for (auto& vertex : back.corners) vertex.u = 1 - vertex.u;
        moving_.push_back(back);
        if (hidden) continue;
        const auto resource = block(*slot);
        if (auto f = wall(resource)) {
            if (pose) {
                f->u += (f->u < .5 ? -1 : 1) * pose->offset.x / 64.;
                f->v += (f->v < .5 ? -1 : 1) * pose->offset.y / 64.;
                if (f->u <= 0 || f->u >= 1 || f->v <= 0 || f->v >= 1) continue;
            }
            const auto n = normal(edge);
            add({f->type, "Panel", resource, i, bool(pose)}, *f, center(edge, *f) + n * clearance,
                std::atan2(n.y, n.x));
        }
    }
}

vortex::IndexedRadiance Scene::update(const TextureSlots& textures, CameraPose eye,
                                      vortex::first_person::RenderWorkers& workers) {
    const auto& level = assets_.level;
    eye_ = eye;
    const bool loadProfile = !geometry_ && !assets_.lightingProfile.empty();
    const bool layoutChanged = !geometry_ || layout_ != level.geometry_revision();
    if (layoutChanged) build(textures);
    const bool refresh = reload_ || layoutChanged || materials_ != level.material_revision();
    const bool ambientChanged = environment(textures, refresh);
    if (loadProfile) load_profile();
    reload_ = false;
    const auto previousGeometry = geometry_;
    if (refresh) fixtures();
    // The global sky and the independently editable aperture lamps are
    // separate channels in the provider snapshot.
    if (profile_) {
        environment_.sky = diagnostics_.sky ? profile_->controls.sky : vortex::lighting::Color{};
        environment_.bounce = profile_->controls.bounce;
        environment_.occlusion = profile_->controls.occlusion;
    }
    bool panelChanged = layoutChanged;
    for (unsigned i = 0; i < panelState_.size(); ++i) {
        const auto& p = level.panels()[i];
        const unsigned state = (p.slot() << 8) | level.doors.state(i).value_or(p.raw[8]);
        if (panelState_[i] != state) {
            panelChanged = true;
            panelState_[i] = state;
        }
    }
    if (panelChanged || previousGeometry != geometry_) ++scene_;
    bool changed = panelChanged || refresh;
    if (changed) {
        panels(textures);
        if (profile_) {
            bind_materials(refresh);
            if (diagnostics_.fixtures)
                for (const auto& added : profile_->additions) {
                    lights_.push_back(added);
                    sources_.push_back({"profile", "Free", 0, unsigned(added.id), false, false});
                }
        }
        fixtureCount_ = lights_.size();
    }
    changed |= ambientChanged;
    for (auto& d : drives_) {
        if (ambient_ != level.ambient_revision())
            d.programmed = level.attribute(d.x, d.y, 0) >= 32;
        else if (!d.programmed)
            continue;
        const auto selector = level.ambient_light(d.x, d.y);
        if (selector == d.selector) continue;
        d.selector = selector;
        lights_[d.light].intensity = std::min(256., d.nominal * strength_[selector]);
        changed = true;
    }
    ambient_ = level.ambient_revision();
    for (auto& a : animations_) {
        const auto image = level.instances().cells[a.placement].image();
        if (image == a.image) continue;
        sources_[a.light].resource = a.image = image;
        auto& light = lights_[a.light];
        const auto f = image < spriteTypes_.size() ? spriteTypes_[image] : std::nullopt;
        double power = f ? f->power * level_gain(level.number()) * diagnostics_.intensity : 0.;
        if (profile_) {
            const auto it = profile_->edits.find(light.id);
            if (it != profile_->edits.end()) power = std::min(256., power * it->second.scale);
        }
        if (power != light.intensity) {
            changed = true;
            light.intensity = power;
        }
    }
    const auto& shots = level.projectiles;
    const bool dynamic = diagnostics_.combat && (!shots.flashes().empty() ||
                                                 std::any_of(shots.records().begin(), shots.records().end(),
                                                             [](const auto& shot) { return !shot.impact; }));
    changed |=
        dynamic != transient_ || (dynamic && (flights_ != shots.revision() || time_ != shots.seconds()));
    changed |= profile_ && time_ != shots.seconds() && profile_->changes(time_, shots.seconds());
    if (changed || diagnostics_.testSource) {
        transient_ = dynamic;
        time_ = shots.seconds();
        flights_ = shots.revision();
        combat(!refresh && !panelChanged);
        vortex::lighting::Settings settings;
        settings.mode = diagnostics_.mode;
        settings.isolate = diagnostics_.isolate;
        settings.indirectOnly = diagnostics_.indirectOnly;
        settings.occlusionOnly = diagnostics_.occlusionOnly;
        if (!diagnostics_.isolate) settings.environment = &environment_;
        settings.fixedRevision = geometry_;
        settings.ambient = {};
        settings.spacing = .25;
        static const std::vector<vortex::lighting::Surface> defaults;
        if (profile_) {
            if (diagnostics_.ambient && !diagnostics_.isolate) settings.ambient = profile_->controls.ambient;
            settings.attenuation = profile_->controls.attenuation;
        }
        const auto& policies = profile_ ? profile_->policies : defaults;
        try {
            field_.update(fixed_, moving_, atlas_, policies, scene_, lights_, time_, settings, &workers);
        } catch (const std::logic_error& e) {
            if (!profile_) throw;
            // A valid but excessively broad authored light can exceed the field budget.
            std::cerr << "Lighting profile ignored: " << e.what() << '\n';
            profile_.reset();
            reload_ = true;
            build(textures);
            ++scene_;
            return update(textures, eye, workers);
        }
        ++revision_;
    }
    return {this,
            [](const void* ctx, vortex::Receiver face, int x, int y, unsigned id, double u, double v) {
                return static_cast<const Scene*>(ctx)->sample(face, x, y, id, u, v);
            },
            [](const void* ctx, double x, double y, std::size_t image) {
                const auto& scene = *static_cast<const Scene*>(ctx);
                const auto at = [&](double z) {
                    return scene.field_.sample({x, y, z}, scene.atlas_).rgb();
                };
                const auto& masks = scene.spriteMasks_;
                const auto* mask =
                    image < masks.size() && !masks[image].empty() && scene.diagnostics_.fixtures &&
                            !scene.diagnostics_.isolate && x >= 0 && x < 128 && y >= 0 && y < 128 &&
                            (!scene.profile_ || !scene.profile_->darkSprites.count(unsigned(y) * 128 + unsigned(x))) &&
                            scene.strength_[scene.assets_.level.ambient_light(unsigned(x), unsigned(y))] > 0
                        ? masks[image].data()
                        : nullptr;
                return vortex::IndexedBillboardLight{at(.94), at(.5), at(.06), mask};
            },
            [](const void* ctx, vortex::Receiver face, int x, int y, unsigned id) {
                const auto& s = *static_cast<const Scene*>(ctx);
                using R = vortex::Receiver;
                if (s.diagnostics_.isolate || !s.diagnostics_.fixtures || face == R::Floor || face == R::Band)
                    return false;
                if (s.profile_) {
                    const unsigned cell = unsigned(y * 128 + x);
                    if (face == R::Wall) {
                        const auto ref = 4 * cell + face_index(id);
                        if (!s.profile_->emits('W', ref) || !s.profile_->emits('V', ref)) return false;
                    }
                    if (face == R::Ceiling && !s.profile_->emits('C', cell)) return false;
                    if (face == R::Panel && !s.profile_->emits('P', id)) return false;
                }
                if (face == R::Wall && !s.cells_[y * 128 + x].inset) {
                    x += int(id == vortex::gridMaxX) - int(id == vortex::gridMinX);
                    y += int(id == vortex::gridMaxY) - int(id == vortex::gridMinY);
                }
                return unsigned(x) < 128 && unsigned(y) < 128 &&
                       s.strength_[s.assets_.level.ambient_light(x, y)] > 0;
            },
            [](const void*, int, int) { return 4u; },
            true};
}

void Scene::combat(bool currentGeometry) {
    lights_.resize(fixtureCount_);
    sources_.resize(fixtureCount_);
    const auto append = [&](Light light, const char* type, unsigned resource) {
        light.intensity *= diagnostics_.intensity;
        light.radius *= diagnostics_.radius;
        light.shadows = diagnostics_.shadows;
        sources_.push_back({type, "Transient", resource, unsigned(light.id), true, false});
        lights_.push_back(std::move(light));
    };
    if (transient_) {
        const auto& shots = assets_.level.projectiles;
        for (auto pulse : shots.flashes()) {
            const auto kind = pulse.id >> 60;
            if (kind == 2) {
                const auto tip = pulse.position + pulse.direction() * .16;
                // On an atlas replacement the last Field still names the
                // previous cutouts. Query the new batches directly once.
                const auto clear = [&](const auto& faces) {
                    const auto value = profile_
                            ? vortex::lighting::transmission(pulse.position, tip, faces, atlas_, profile_->policies)
                            : vortex::lighting::transmission(pulse.position, tip, faces, atlas_);
                    return value == vortex::lighting::white;
                };
                if (currentGeometry ? field_.throughput(pulse.position, tip, atlas_) == vortex::lighting::white : clear(fixed_) && clear(moving_))
                    pulse.position = tip;
            }
            append(std::move(pulse), kind == 2 ? "muzzle" : kind == 3 ? "impact" : "burst", 0);
        }
        for (const auto& shot : shots.records())
            if (auto source = flight_light(shot)) append(std::move(*source), "flight", shot.type);
    }
    if (diagnostics_.testSource) {
        Light test;
        test.position = {eye_.x / 65536., eye_.y / 65536., .58};
        test.id = UINT64_MAX;
        test.radius = 4;
        test.width = test.height = 0;
        test.color = {1, 0, .72f};
        test.intensity = 1.35;
        append(std::move(test), "test", 0);
    }
}

std::uint32_t Scene::weapon_gain() const {
    const auto ray = assets_.camera.direction(eye_.heading);
    const auto forward = vortex::spatial::unit({double(ray.dx), double(ray.dy), 0});
    const Vector hand{eye_.x / 65536., eye_.y / 65536., .39};
    const auto tip = hand + forward * .19;
    const auto light = field_.sample(field_.throughput(hand, tip, atlas_) == vortex::lighting::white ? tip : hand, atlas_);
    return vortex::IndexedRadiance::modulation | (light * .85 + vortex::lighting::white * .043).rgb();
}

bool Scene::visible(Vector from, Vector to) const {
    return field_.visible(from, to, atlas_);
}

std::uint32_t Scene::sample(vortex::Receiver face, int x, int y, unsigned id, double u, double v) const {
    if (unsigned(x) >= 128 || unsigned(y) >= 128) return 0;
    const auto& c = cells_[y * 128 + x];
    unsigned index = 0;
    using R = vortex::Receiver;
    switch (face) {
    case R::Floor:
        index = c.floor;
        break;
    case R::Ceiling:
        index = c.ceiling;
        v = 1 - v;
        break;
    case R::Actor:
        return 0; // Billboards use element positions and heights.
    case R::Wall:
        index = c.walls[face_index(id)];
        u = c.inset ? 1.5 - 2 * u : 1 - u;
        break;
    case R::Band:
        index = c.bands[face_index(id)];
        u = 1 - u;
        break;
    case R::Panel:
        if (id >= panelFace_.size() || !panelFace_[id]) return 0;
        index = panelFace_[id];
        const auto edge = panel_cell(assets_.level.panels()[id]).frame();
        const auto n = normal(edge);
        if ((eye_.x / 65536. - edge.a.x) * n.x + (eye_.y / 65536. - edge.a.y) * n.y < 0) {
            ++index;
        } else {
            u = 1 - u;
        }
        break;
    }
    if (!index) return 0;
    return field_.map().radiance(index - 1, u, v);
}
}
