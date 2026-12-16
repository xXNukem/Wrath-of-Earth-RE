#pragma once
#include "render/level_assets.h"
#include <cmath>
#include <limits>
#include <stdexcept>

namespace woe {
inline std::optional<CameraPose> apply_trial(LevelAssets& assets,const vortex::world::Trial& t) {
    std::optional<CameraPose> start;
    using C=vortex::world::Change;
    for (const auto& e:t.changes) {
        if (e.kind==C::start) {
            const auto& v=e.values;
            if (!(v[0]>=0 && v[0]<128 && v[1]>=0 && v[1]<128))
                throw std::invalid_argument("Start outside the map");
            CameraPose pose{std::uint32_t(v[0]*65536),std::uint32_t(v[1]*65536),0};
            double best=std::numeric_limits<double>::max();
            for (unsigned a=0;a<4096;a+=2) {
                const auto d=assets.camera.direction(std::uint16_t(a));
                const auto diff=std::abs(std::remainder(std::atan2(d.dy,d.dx)-v[2],2*std::acos(-1.)));
                if (diff<best) { best=diff; pose.heading=std::uint16_t(a); }
            }
            start=pose;
        }
        if (e.kind==C::surface || (e.kind==C::cell && e.slot<3)) {
            if (e.kind==C::cell && !(e.values[0]>=0 && e.values[0]<256))
                throw std::invalid_argument("Invalid cell texture");
            const auto id=e.kind==C::surface?e.slot:std::size_t(e.values[0]);
            if (id>=assets.textures.size() || !assets.textures[id])
                throw std::invalid_argument("Texture slot is absent");
        }
    }
    assets.level.apply_trial(t);
    if (start && assets.level.attribute(start->x>>16,start->y>>16,4))
        throw std::invalid_argument("Start is inside a wall");
    return start;
}
}
