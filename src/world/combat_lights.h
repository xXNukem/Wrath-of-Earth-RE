#pragma once
#include <vortex/core/graphics/light.h>
#include <optional>

namespace woe {
struct Projectile;
std::optional<vortex::lighting::Light> flight_light(const Projectile&);
}
