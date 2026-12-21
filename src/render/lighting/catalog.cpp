#include "render/lighting/catalog.h"

#include "resources/normal_palette.h"
#include "resources/texture_library.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe::vdl {
namespace {
constexpr Fixture fluorescent{"fluorescent", {.72f, .87f, 1}, 2.46, .52};
constexpr Fixture terminal{"terminal", {.36f, .98f, .7f}, 1.65, .49, .5, .4};
constexpr Fixture display{"display", {.32f, .74f, 1}, 1.7, .54, .5, .43};
constexpr Fixture arc{"arc", {.28f, .58f, 1}, 1.85, .56};
constexpr Fixture torch{"torch", {1, .45f, .13f}, 2.05, .68, .5, .37};
constexpr Fixture core{"core", {1, .38f, .76f}, 1.52, .39};
constexpr Fixture lamp{"lamp", {.94f, .95f, 1}, 2.50, .61, .5, .18, true};
constexpr Fixture pendant{"pendant", {.74f, .95f, 1}, 2.85, .74, .5, .085, true};
constexpr Fixture tank{"tank", {.36f, 1, .28f}, 1.36, .32, .5, .46};
}

// Scale only incident light. The original A0 response remains in the driver tables.
double level_gain(unsigned n) {
    constexpr std::array<double, 12> gain{.75, .99, .62, .77, .88, .61, .71, .79, .69, 1.06, .63, .59};
    return gain.at(n);
}

std::optional<Fixture> ceiling(unsigned block) {
    switch (block) {
    case 120:
    case 421:
    case 1001:
        return fluorescent;
    case 62:
    case 121:
        return Fixture{"lamp", lamp.color, lamp.radius, lamp.power};
    case 602:
        return arc;
    case 1304:
        return core;
    default:
        return {};
    }
}

std::optional<Fixture> wall(unsigned block) {
    switch (block) {
    case 15:
    case 16:
    case 421:
    case 669:
        return fluorescent;
    case 65:
    case 359:
    case 361:
    case 369:
    case 370:
        return Fixture{"tube bank", {.35f, .86f, 1}, 1.8, .48};
    case 68:
    case 237:
    case 846:
    case 852:
    case 992:
    case 1056:
        return Fixture{"indicator", {.43f, 1, .6f}, .62, .12, .76, .53};
    case 144:
    case 700:
        return Fixture{"terminal", terminal.color, 1.1, .23, .26, .4};
    case 145:
    case 701:
        return Fixture{"terminal", terminal.color, 1.1, .23, .68, .37};
    case 67:
    case 224:
    case 238:
    case 242:
    case 245:
    case 447:
    case 448:
    case 847:
    case 848:
    case 850:
    case 853:
    case 990:
    case 994:
    case 1101:
    case 1102:
    case 1103:
    case 1104:
    case 1105:
    case 1106:
    case 1107:
    case 1108:
    case 1109:
    case 1110:
    case 1111:
    case 1112:
    case 1113:
    case 1114:
    case 1115:
    case 1116:
    case 1117:
    case 1118:
    case 1119:
    case 1120:
        return terminal;
    case 851:
    case 871:
    case 872:
    case 873:
    case 989:
    case 991:
    case 993:
    case 1054:
        return display;
    case 799:
    case 808:
    case 809:
    case 810:
    case 100:
    case 101:
    case 102:
    case 105:
    case 106:
    case 107:
    case 602:
        return arc;
    // Successive panels show a diminishing discharge. Block 163 is empty.
    case 157:
    case 158:
    case 159:
    case 160:
    case 161:
    case 162:
        return Fixture{"arc", arc.color, arc.radius, .45 - .045 * (block - 157)};
    case 1147:
    case 1148:
    case 1149:
    case 1150:
    case 1151:
        return Fixture{"arc", arc.color, 1.56, .38, .5, .75};
    case 882:
    case 883:
    case 884:
    case 885:
        return Fixture{"beacon", {1, .14f, .07f}, 1.53, block == 882 || block == 885 ? .28 : .41, .5, .43};
    case 896:
        return Fixture{"indicator", {1, .18f, .08f}, .76, .22, .5, .52};
    case 340:
    case 341:
    case 351:
    case 352:
        return torch;
    case 1252:
    case 1253:
        return Fixture{"torch", torch.color, 1.75, .41, .5, .4};
    case 1260:
    case 1261:
    case 1262:
    case 1263:
    case 1264:
    case 1265:
    case 1266:
    case 1267: {
        constexpr std::array<double, 4> flame{.43, .48, .54, .39};
        return Fixture{"torch", {1, .46f, .13f}, 1.7, flame[block % 4], block < 1264 ? .08 : .92, .42};
    }
    case 1304:
        return core;
    case 1359:
        return Fixture{"strip", core.color, .93, .235};
    default:
        return {};
    }
}

// Only the lit glass, discharge or phosphor survives the shade table.
// Work in the same LIB byte order as the sampler, before any UV permutation.
void mask(IndexedTexture& image, unsigned block, const NormalPalette& palette) {
    if (!wall(block) && !ceiling(block)) return;
    image.emission.resize(image.indices.size());
    for (unsigned i = 0; i < image.indices.size(); ++i) {
        const auto index = image.indices[i];
        const auto rgb = palette.rgb8(index);
        const auto hi = std::max({rgb[0], rgb[1], rgb[2]});
        const auto lo = std::min({rgb[0], rgb[1], rgb[2]});
        const int u = i / 64, v = i % 64;
        bool lit = hi >= 175 && hi - lo >= 60;
        if (block == 120 || block == 421 || block == 1001 || block == 15 || block == 16 || block == 669 ||
            block == 62 || block == 121)
            lit = lo >= 205 && u >= 3 && u < 61 && v >= 3 && v < 61;
        if (block == 1359 || block == 1304) lit = rgb[0] >= 222 && rgb[2] >= 120 && rgb[2] > rgb[1] + 35;
        if (block >= 871 && block <= 873) lit = v > 8 && v < 55 && hi >= 137;
        if (block == 65 || (block >= 100 && block <= 107) || (block >= 157 && block <= 162))
            lit = rgb[2] >= 212 && rgb[2] >= rgb[0];
        image.emission[i] = index && lit;
    }
}

// FNV-1a of decoded 64x64 level-bank indices. Never match a common item,
// weapon or actor by its local frame number. Selected fire frames have
// different energy but a shared origin, preserving cached visibility.
std::optional<Fixture> decoration(const std::vector<std::uint8_t>& indices) {
    std::uint32_t key = 2166136261u;
    for (auto index : indices)
        key = (key ^ index) * 16777619u;
    switch (key) {
    case 0x36a2a31a:
    case 0x00d29a87:
    case 0xab59afca:
    case 0xb9de13ca:
    case 0x1da776ca:
    case 0x8f920bca:
        return pendant;
    case 0x289bba6a:
    case 0xaa459a35:
    case 0x3458357f:
    case 0x365f0f34:
        return lamp;
    case 0xadcf8b44:
    case 0xa12be94d:
        return Fixture{"coil", {.28f, .92f, 1}, 1.8, .48};
    case 0x30200add:
    case 0xcdc66509:
    case 0x070dc817:
    case 0x69f68f9f:
    case 0x8c177a52:
    case 0xac9898c4:
    case 0x2e982509:
    case 0x85328de2:
    case 0x49f57469:
    case 0x7b001293:
    case 0xb0804360:
    case 0x83fa392b:
    case 0x89a2d1e4:
        return tank;
    case 0x28d81589:
    case 0x9c6e0720:
    case 0x12c01cc5:
    case 0x0c94abe3:
    case 0xaab4eb75:
    case 0xd0dc1346:
    case 0x508f80f1:
    case 0x6985e9fa:
        return Fixture{"fire", {1, .46f, .12f}, 2.2, .62, .5, .81};
    case 0x3dbe3fe0:
    case 0x381d24d3:
    case 0x4640a166:
    case 0xd0b94503:
    case 0x0c343faa:
    case 0xbc383b01:
    case 0x9c648c64:
    case 0x772e39d9:
        return Fixture{"fire", {1, .38f, .07f}, 2.5, .76, .5, .72};
    case 0xa86ecda2:
    case 0x30e9392e:
    case 0xa05c6354:
    case 0x5c4e2508:
    case 0x8d682edd:
    case 0x1a570e25:
    case 0xaa481ecb:
    case 0x70a2437d:
        return torch;
    case 0x0063ff7e:
    case 0xf79265ad:
    case 0x984a3b04:
    case 0x48b8af5e:
    case 0x007b3ab3:
    case 0x17ee5f35:
    case 0x70d1c15e:
    case 0x2c03bc24:
    case 0x1f28db66:
    case 0xc76c7a3d:
    case 0x8a17c7df:
    case 0xf36a255e:
        return Fixture{"plasma", {1, .21f, .09f}, 1.95, .49};
    case 0x6866dadf:
    case 0x0c53222e:
    case 0xaccb2036:
    case 0x4d1817b2:
    case 0xf52b0ed7:
    case 0xc4b9849e:
    case 0x93be5523:
    case 0x3eaf7fc7:
    case 0x1fb330a1:
    case 0xc7432de0:
    case 0xce758946:
    case 0x3d51d1da:
        return Fixture{"plasma", {.2f, 1, .25f}, 1.9, .46};
    default:
        return {};
    }
}
}
