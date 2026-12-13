#pragma once
#include "world/level_script.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
// Scripted VGA page; the indices stay resident in the presentation cache.
// Generation changes when 576Ah replaces the page and erases its annotations.
struct HudPage {
    int screen=-1;
    unsigned light=25;
    bool fadingOut{};
    std::uint64_t generation{};
    std::vector<HudCommand> drawing;
    std::optional<unsigned> portrait;
    int eyes{},mouth{};
};

}
