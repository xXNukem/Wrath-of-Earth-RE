#pragma once

#include "render/lighting/catalog.h"
#include "render/lighting/profile.h"
#include "resources/texture_library.h"
#include "world/camera_pose.h"

#include <vortex/core/geometry/slide.h>
#include <vortex/core/graphics/indexed_radiance.h>
#include <vortex/render/first_person/sprites/sprite_types.h>
#include <vortex/render/lighting.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace woe {
struct LevelAssets;
namespace vdl {
struct Diagnostics {
    bool ambient = true, sky = true, fixtures = true, combat = true, shadows = true;
    bool indirectOnly{}, occlusionOnly{}, testSource{};
    double intensity = 1, radius = 1;
    std::uint64_t isolate{};
    vortex::lighting::Mode mode{};
};
struct Source {
    const char* type;
    const char* family;
    unsigned resource, instance;
    bool animated;
    bool followsCell = true;
};

// Borrows the current level and reads the decoded sprite bank at construction. The renderer destroys
// this cache before replacing the level. Worker reads end before the next update.
class Scene {
public:
    Scene(const LevelAssets&, const vortex::sprites::Bank&);
    vortex::IndexedRadiance update(const TextureSlots&, CameraPose, vortex::first_person::RenderWorkers&);
    void inspect(Diagnostics options) {
        diagnostics_ = options;
        reload_ = true;
    }
    // Provider-only snapshot, before combat. All returned data is owned.
    vortex::world::LightingSnapshot publish();
    const auto& sprite_masks() const { return spriteMasks_; }
    const auto& environment() const { return environment_; }
    std::uint32_t weapon_gain() const;
    const auto& sources() const { return sources_; }
    const auto& lights() const { return lights_; }
    std::uint32_t incident(double x, double y, double z) const {
        return field_.sample({x, y, z}, atlas_).rgb();
    }
    const auto& moving_receivers() const { return moving_; }
    const auto& receivers() const { return fixed_; }
    const auto& radiance() const { return field_.map(); }
    const auto& statistics() const { return field_.stats(); }
    bool visible(vortex::lighting::Vector from, vortex::lighting::Vector to) const;
    std::uint64_t updates() const { return revision_; }

private:
    using Tile = vortex::perspective::Tile;
    using Light = vortex::lighting::Light;
    using Vector = vortex::lighting::Vector;
    struct Cell {
        unsigned floor{}, ceiling{};
        std::array<unsigned, 4> walls{}, bands{};
        bool inset{};
    };
    struct Animation {
        unsigned placement, light, image;
    };
    const LevelAssets& assets_;
    std::unique_ptr<Profile> profile_;
    void load_profile();
    void bind_materials(bool refresh);
    vortex::lighting::Field field_;
    vortex::perspective::Catalog atlas_;
    vortex::perspective::Batch fixed_, moving_;
    struct Wall {
        unsigned cell, side, index;
        vortex::Segment edge;
    };
    std::vector<Wall> walls_;
    std::vector<unsigned> ceilings_;
    std::vector<Cell> cells_;
    std::vector<Light> lights_;
    std::vector<Source> sources_;
    struct Drive {
        unsigned light, x, y;
        double nominal;
        std::uint8_t selector;
        bool programmed;
    };
    std::vector<Drive> drives_;
    std::vector<Animation> animations_;
    std::vector<unsigned> panelState_, panelFace_;
    std::vector<std::optional<Fixture>> spriteTypes_;
    Diagnostics diagnostics_{};
    bool reload_{}, transient_{};
    std::size_t fixtureCount_{};
    std::uint64_t flights_{};
    double time_{};
    vortex::lighting::Environment environment_;
    std::array<double, 256> strength_{};
    std::vector<unsigned> programs_;
    void calibrate();
    bool environment(const TextureSlots&, bool refresh);
    void apertures();
    void combat(bool currentGeometry);
    std::vector<std::vector<std::uint8_t>> spriteMasks_;
    Tile clearTile_{};
    std::array<Tile, 256> tiles_{}, roofs_{};
    std::array<vortex::Rgb, 256> palette_{};
    std::size_t fixedLights_{}, fixedAtlas_{}, fixedDrives_{};
    std::uint64_t revision_{}, geometry_{}, layout_{}, materials_{}, scene_{}, ambient_{};
    CameraPose eye_{};
    void build(const TextureSlots&);
    void fixtures();
    void panels(const TextureSlots&);
    void add(Source, Fixture, Vector, double yaw = 0);
    unsigned block(unsigned slot) const;
    std::uint32_t sample(vortex::Receiver, int, int, unsigned, double, double) const;
};
}
}
