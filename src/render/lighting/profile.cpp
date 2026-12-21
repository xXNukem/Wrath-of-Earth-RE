#include "render/lighting/profile.h"

#include "render/level_assets.h"
#include "render/lighting/scene.h"
#include "render/panels/level_panels.h"
#include "render/sprites/level_sprites.h"
#include "render/world_faces.h"
#include "resources/hud_bank.h"

#include <vortex/world/lighting_profile.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace woe::vdl {
namespace {
namespace w = vortex::world;
using vortex::lighting::Light;

// Resource compatibility marker. Hash immutable decoded art, not mutable
// script attributes, replay ticks, actor state or player preferences.
std::string revision(const LevelAssets& assets) {
    std::uint64_t key = 14695981039346656037ULL;
    const auto mix = [&](std::uint8_t v) {
        key = (key ^ v) * 1099511628211ULL;
    };
    for (const auto& texture : assets.textures) {
        mix(bool(texture));
        if (texture)
            for (auto v : texture->indices)
                mix(v);
    }
    for (const auto& sprite : assets.level.sprites())
        for (auto v : sprite)
            mix(v);
    return "VDL3-" + std::to_string(key);
}

bool animated(const Light& lamp) {
    const auto& a = lamp.animation;
    return lamp.enabled &&
           (lamp.birth || lamp.lifetime || a.variation || a.delay ||
            std::any_of(a.tracks.begin(), a.tracks.end(), [](const auto& t) { return t.keys.size() > 1; }));
}

std::uint64_t source_key(char family, unsigned instance) {
    return (std::uint64_t(family) << 32) | instance;
}
}

MaterialBindings wall_bindings(const LevelAssets& assets) {
    MaterialBindings bindings{};
    std::size_t next = 3;
    for (std::size_t slot = 0; slot < assets.textures.size(); ++slot)
        if (assets.textures[slot]) {
            bindings.at(slot) = next;
            next += 3;
        }
    return bindings;
}

w::LightingSnapshot Scene::publish() {
    build(assets_.textures);
    environment(assets_.textures, true);
    fixtures();
    panels(assets_.textures);
    w::LightingSnapshot data;
    data.identity = {"woe_source", std::to_string(assets_.level.number()), revision(assets_)};
    data.environment = environment_;
    data.controls = {{}, environment_.sky, 1, environment_.bounce, environment_.occlusion};
    data.lights = lights_;
    for (std::size_t i = 0; i < sources_.size(); ++i) {
        const auto& s = sources_[i];
        data.labels.emplace(lights_[i].id,
                            std::string(s.family) + " " + s.type + " #" + std::to_string(s.instance) + " @" +
                                std::to_string(s.resource) + (s.animated ? " [animated]" : "") +
                                (s.followsCell ? " [selector]" : ""));
    }
    for (auto slot : wall_bindings(assets_))
        if (slot)
            for (auto i : {slot - 2, slot - 1, slot})
                data.materials[i].range = 1.5;
    return data;
}

Profile::Profile(const LevelAssets& assets) {
    // On a restored game the live doors, lamp frames and selectors can be
    // anywhere in their cycle. Compute offsets against the provider state
    // once, using a separate session that cannot mutate the live simulation.
    const auto initial = LevelAssets::load(assets.directory(), assets.level.number(), {}, assets.commonBank);
    const LevelSprites sprites(initial.level, initial.commonBank->sprites);
    const auto base = Scene(initial, sprites.bank()).publish();
    w::LightingChanges changes;
    const auto edited = w::readLightingProfile(assets.lightingProfile, base, &changes);
    controls = edited.controls;
    walls = wall_bindings(assets);
    for (std::size_t i = 0; i < edited.lights.size(); ++i) {
        const auto& lamp = edited.lights[i];
        if (lamp.id >> 60) throw std::runtime_error("Light ID overlaps reserved event range");
        if (animated(lamp)) temporal.push_back(lamp);
        if (i >= base.lights.size()) {
            if (lamp.id >= (1ULL << 48) && lamp.id < (1ULL << 59))
                throw std::runtime_error("Light ID overlaps reserved fixture range");
            additions.push_back(lamp);
            continue;
        }
        const auto& original = base.lights[i];
        if (!changes.lights.count(lamp.id)) continue;
        // A colour or geometry edit must not freeze native selector or frame changes.
        const auto gain = original.intensity > 0 ? lamp.intensity / original.intensity : 1.;
        edits.emplace(lamp.id, Edit{lamp, lamp.position - original.position, gain});
        if (!lamp.enabled) {
            darkFixtures.insert(lamp.id & 0x0000ffffffffffffULL);
            if (char(lamp.id >> 32) == 'S')
                darkSprites.insert(unsigned(original.position.y) * 128 + unsigned(original.position.x));
        }
    }
    for (const auto& [id, response] : edited.materials) {
        if (!changes.materials.count(id)) continue;
        if (policies.size() <= id) policies.resize(id + 1);
        policies[id].response = response;
    }
}

bool Profile::changes(double from, double to) const {
    for (const auto& light : temporal)
        if (!(light.energy(from) == light.energy(to))) return true;
    return false;
}

double Profile::apply(Light& lamp) const {
    const auto it = edits.find(lamp.id);
    if (it == edits.end()) return 1.;
    const auto& edit = it->second;
    const auto position = lamp.position + edit.offset;
    const auto intensity = std::min(256., lamp.intensity * edit.scale);
    lamp = edit.target;
    lamp.position = position;
    lamp.intensity = intensity;
    return edit.scale;
}

bool Profile::emits(char family, unsigned instance) const {
    return !darkFixtures.count(source_key(family, instance));
}

void Scene::load_profile() {
    try {
        profile_ = std::make_unique<Profile>(assets_);
    } catch (const std::exception& e) {
        std::cerr << "Lighting profile " << assets_.lightingProfile << " ignored: " << e.what() << '\n';
    }
}

void Scene::bind_materials(bool refresh) {
    if (profile_->policies.empty()) return;
    const auto& bindings = profile_->walls;
    const auto& level = assets_.level;
    if (refresh) {
        bool changed = false;
        const auto bind = [&](unsigned face, unsigned tag) {
            changed |= fixed_[face].tag != tag;
            fixed_[face].tag = tag;
        };
        for (unsigned i = 0; i < cells_.size(); ++i) {
            const auto& cell = cells_[i];
            if (!cell.floor) continue;
            const auto floor = bindings[level.attribute(i % 128, i / 128, 1)];
            const auto ceiling = bindings[level.attribute(i % 128, i / 128, 2)];
            bind(cell.floor - 1, floor ? unsigned(floor - 2) : 0);
            bind(cell.ceiling - 1, ceiling ? unsigned(ceiling - 1) : 0);
        }
        for (const auto& face : walls_) {
            const int x = face.cell % 128, y = face.cell / 128;
            const unsigned slot = primary_wall_slot(level, level.attribute(x, y, 4), level.attribute(x, y, 3),
                                                    grid_faces[face.side]);
            bind(face.index, slot < bindings.size() ? unsigned(bindings[slot]) : 0);
        }
        if (changed) ++geometry_;
    }
    for (unsigned i = 0; i < panelFace_.size(); ++i) {
        if (!panelFace_[i]) continue;
        const auto slot = panel_slot(assets_, i);
        const auto first = panelFace_[i] - fixed_.size() - 1;
        const auto hidden = moving_[first].tile.start == clearTile_.start;
        const auto tag = !hidden && slot && *slot < bindings.size() ? unsigned(bindings[*slot]) : 0;
        moving_[first].tag = moving_[first + 1].tag = tag;
    }
}
}
