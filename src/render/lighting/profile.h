#pragma once

#include <vortex/render/lighting.h>
#include <vortex/world/lighting_snapshot.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

namespace woe {
struct LevelAssets;
namespace vdl {
// One native slot has three consecutive provider materials after the sky.
// Both trial conversion and profile binding use this order.
using MaterialBindings = std::array<std::size_t, 256>;
MaterialBindings wall_bindings(const LevelAssets&);

// A level owns a validated selection of overrides only when explicitly requested.
// Free sources are appended after native fixtures, never to the simulation.
struct Profile {
    struct Edit {
        vortex::lighting::Light target;
        vortex::lighting::Vector offset;
        double scale;
    };
    vortex::world::LightControls controls;
    std::map<std::uint64_t, Edit> edits;
    std::vector<vortex::lighting::Light> additions;
    std::set<unsigned> darkSprites;
    std::set<std::uint64_t> darkFixtures;
    std::vector<vortex::lighting::Surface> policies;
    MaterialBindings walls{};
    bool changes(double from, double to) const;
    std::vector<vortex::lighting::Light> temporal;

    explicit Profile(const LevelAssets&);
    double apply(vortex::lighting::Light&) const;
    bool emits(char family, unsigned instance) const;
};
}
}
