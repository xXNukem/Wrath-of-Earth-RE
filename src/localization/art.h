#pragma once

#include <vortex/core/graphics/pixel_canvas.h>

#include <cstdint>
#include <map>
#include <vector>

namespace woe {
class RscArchive;
struct HudResources;
namespace localization {
using ScrollRows = std::map<unsigned,std::vector<std::uint8_t>>;
ScrollRows scroll(RscArchive&, bool credits);
void security_card(const HudResources&, vortex::IndexedCanvas, int x, int y);
void landing_display(const HudResources&, unsigned frame, std::vector<std::uint8_t>& page);
}
}
