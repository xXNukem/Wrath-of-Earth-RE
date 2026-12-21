#include "world/combat_lights.h"
#include "world/projectiles.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace woe {
namespace {
using namespace vortex::lighting;
struct Profile {
    Color color;
    double trail;
    bool explosive{};
};
// Normal bank 78..96. Types 60..62 share the same rocket motor.
constexpr Color red{1, .32f, .16f}, blue{.27f, .61f, 1}, green{.28f, 1, .36f}, orange{1, .54f, .14f};
constexpr std::array<Profile, 21> profiles{{{red, .48},          {blue, .58},
                                            {blue, .46},         {green, .62},
                                            {orange, .23, true}, {orange, .27, true},
                                            {orange, .22, true}, {green, .48},
                                            {red, .42},          {{1, .84f, .32f}, .23},
                                            {blue, .52},         {orange, .25, true},
                                            {green, .61, true},  {red, .19, true},
                                            {blue, .6},          {{1, .23f, .71f}, .55, true},
                                            {red, .12},          {red, .14},
                                            {red, .35},          {orange, .32, true},
                                            {green, .5}}};
const Profile* profile(const Projectile& shot) {
    return shot.type >= 56 && shot.type <= 76 ? &profiles[shot.type - 56] : nullptr;
}
Light source(const Projectile& shot, Color color, unsigned kind) {
    Light l;
    l.id = (std::uint64_t(kind) << 60) | (shot.generation & 0x0fffffffffffffffull);
    l.color = color;
    l.position = {shot.x / 65536., shot.y / 65536., .46};
    l.width = l.height = 0;
    l.falloff = 1.42;
    return l;
}
void envelope(Light& l, double now, double duration) {
    l.birth = now;
    l.lifetime = l.animation.duration = duration;
    l.animation.repeat = Repeat::Once;
    l.animation.tracks[0].keys = {{0, 1}, {.2, 1}, {.54, .4}, {1, 0}};
}
}

std::optional<vortex::lighting::Light> flight_light(const Projectile& shot) {
    const auto* p = profile(shot);
    if (!p || shot.impact) return {};
    auto light = source(shot, p->color, 1);
    light.intensity = p->trail;
    light.radius = 1.2 + p->trail;
    return light;
}

void Projectiles::muzzle(const Projectile& shot, double dx, double dy, bool burst) {
    if (!capture_) return;
    const auto* p = profile(shot);
    if (!p) return;
    auto l = source(shot, p->color, burst ? 4 : 2);
    l.yaw = std::atan2(dy, dx);
    l.position.z = burst ? .21 : shot.owner ? .55 : .43;
    l.intensity = burst ? 1.24 : shot.owner ? .81 : shot.type == 58 ? .85 : .99;
    l.radius = burst ? 3.65 : shot.owner ? 2.85 : 3.5;
    envelope(l, seconds(), burst ? .32 : shot.type == 58 ? .125 : .176);
    pulses_.submit(std::move(l));
}

void Projectiles::mine_flash(std::uint32_t x, std::uint32_t y) {
    if (!capture_) return;
    Projectile explosion;
    explosion.x = x;
    explosion.y = y;
    explosion.generation = ++serial_;
    auto l = source(explosion, orange, 4);
    l.position.z = .29;
    l.radius = 3.65;
    l.intensity = 1.28;
    envelope(l, seconds(), .49);
    pulses_.submit(std::move(l));
}

void Projectiles::impact_flash(const Projectile& shot, bool destruction) {
    if (!capture_) return;
    const auto* p = profile(shot);
    if (!p) return;
    // Last accepted substep on the incident side of the contact.
    const bool blast = p->explosive || (destruction && shot.impactCount >= 8);
    auto l = source(shot, p->color, 3);
    l.radius = blast ? 3.1 : 1.42;
    l.intensity = blast ? 1.12 : .53;
    envelope(l, seconds(), blast ? .36 : .14);
    if (blast) l.animation.tracks[3].keys = {{0, 1}, {1, .35}};
    pulses_.submit(std::move(l));
}
}
