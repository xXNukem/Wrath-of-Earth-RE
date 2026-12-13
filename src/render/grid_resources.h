#pragma once

#include "render/frame.h"
#include <vortex/render/first_person/indexed_grid.h>
#include "resources/texture_library.h"

namespace woe {
class Level;
class ShadeTables;

// Borrow the active level and its LIB slots, never an individual slot.
struct GridResources {
    const Level& level;
    const TextureSlots& textures;
    vortex::IndexedLighting lighting(const ShadeTables&, Shading) const;
    static vortex::IndexedMaterial image(const void*,unsigned slot);
    static vortex::first_person::GridWallStyle walls(Shading);
};
}
