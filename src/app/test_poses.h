#pragma once
#include "world/camera_pose.h"
#include <vector>
#include <string_view>

namespace woe {
// Manual inspection viewpoints only. F12 advances the camera in the current level.
inline std::vector<CameraPose> test_poses(std::string_view name) {
    if (name == "vdl-author") return {{0x198000, 0x7a8000, 0x800}};
    if (name == "vdl-probe") return {{0x588000, 0xb8000, 0x400}, {0x2b8000, 0x238000, 0x800}};
    if (name == "blackout")
        return {{0x1b8000, 0x748000, 0xc00}, {0x1b8000, 0x718000, 0},     {0x328000, 0x368000, 0x800},
                {0x2b8000, 0x238000, 0x800}, {0x128000, 0x3a8000, 0xc00}, {0x5f8000, 0xd8000, 0xc00},
                {0x338000, 0x5c8000, 0xc00}};
    if (name == "alien-key") return {{0x6a8000,0x7e8000,0x400},{0x168000,0x798000,0},{0x6a8000,0x7e8000,0x400}};
    if (name == "drift-008") return {{0x108000,0x148000,0x800}};
    if (name == "mine-entrance") return {{0x4f8000,0x018000,0xc00}};
    if (name == "switch") return {{0x4e8000,0x188000,0x400}, {0x488000,0x158000,0x400}};
    if (name == "field") return {{0x548000,0x248000,0x800}, {0x4a8000,0x268000,0xc00}};
    if (name == "controls") return {{0x668000,0x118000,0x800}, {0x6f8000,0x1a8000,0x800},
                                    {0x728000,0x058000,0x800}, {0x7c8000,0x028000,0x800}};
    if (name == "subducator") return {{0x0e8000,0x5d8000,0x800}};
    if (name == "rad-out") return {{0x648000,0x0b8000,0x800}};
    if (name == "door-vertical") return {{0x128000,0x378000,0x400}};
    if (name == "door-lateral") return {{0x128000,0x418000,0xc00}};
    if (name == "79.5,3.5") return {{0x4f8000,0x038000,1024}};
    if (name == "25.5,19.5") return {{0x198000,0x138000,1024}};
    return {};
}
}
