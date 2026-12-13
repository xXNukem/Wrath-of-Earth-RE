#pragma once
#include "resources/texture_library.h"
#include <vortex/gpu/indexed_grid_scene.h>

namespace woe {
class ShadeTables;
class Panorama;
void replace_materials(vortex::gpu::IndexedGridScene&,const TextureSlots&,const Panorama&,const ShadeTables&);
}
