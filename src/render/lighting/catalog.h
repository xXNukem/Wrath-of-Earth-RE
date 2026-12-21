#pragma once

#include <vortex/core/graphics/light.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
struct NormalPalette;
struct IndexedTexture;
}
namespace woe::vdl {
struct Fixture {
    const char* type;
    vortex::lighting::Color color;
    double radius, power;
    double u = .5, v = .5; // Top-left texture origin. Billboard X stays anchored.
    bool cellPoweredSprite = false;
};

std::optional<Fixture> ceiling(unsigned block);
std::optional<Fixture> wall(unsigned block);
std::optional<Fixture> decoration(const std::vector<std::uint8_t>& indices);
void mask(IndexedTexture&, unsigned block, const NormalPalette&);
double level_gain(unsigned number);
}
