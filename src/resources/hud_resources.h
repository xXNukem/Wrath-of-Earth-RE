#pragma once

#include "localization/catalog.h"
#include "resources/hud_bank.h"
#include "resources/defeat_page.h"
#include "resources/hud_screen.h"
#include <vortex/input/pointer.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace woe {
// Coordinates are logical DOS pixels. Cursor rectangles include both endpoints.
struct HudCursorRegion {
    unsigned left, top, right, bottom, cursor;
};

struct HudGlyph {
    unsigned width;
    std::array<std::uint8_t, 4 * 5> columns; // Five rows per column, zero transparent.
};

// Near function addresses stored by DOS in the 12-byte input descriptors.
enum class HudAction : unsigned {
    none=0, use=0x2430, drag=0x2bb0, release=0x2b7c, previousMessage=0x4cbc,
    nextMode=0x2da0, previousMode=0x2db1, increaseContrast=0x3520, decreaseContrast=0x34e9,
    infrared=0x35f4, dropItem=0xbc88, useItem=0xbcdc, pickup=0xbc00, objectEvent=0x681f, compact=0x3614,
    panLeft=0xb698, panRight=0xb6c4, panUp=0xb6f0, panDown=0xb71c, centre=0xb748,
    radius=0xc18c, mark=0xb780, clear=0xb874, scan=0xb8d4
};

struct HudResources {
    Language language = Language::english;
    static constexpr int visor_x = 32, visor_y = 7, visor_width = 256, visor_height = 164;
    static constexpr int frame_piece = 30, frame_x = 12, frame_y = 2;
    // 9D20h starts at the lower right and reads 47 heading columns right to left.
    static constexpr int compass_right = 183, compass_bottom = 75, compass_columns = 47;
    // Left edge of each four-pixel gauge on the fixed lower VGA panel.
    static constexpr std::array<int, 6> gauge_x{4, 24, 44, 64, 84, 104};
    static constexpr int gauge_bottom = 237;
    static constexpr int portrait_x = 248, portrait_y = 184, portrait_size = 48;
    struct Panel { unsigned byteX, centerY, halfWidthBytes, halfHeight; bool shaded; unsigned mode; };
    std::array<Panel,65> panels;
    using Text = std::vector<std::uint8_t>;
    Text modeLabel, xLabel, yLabel, radiusLabel, hostileLabel, friendlyLabel;
    std::array<Text,2> armingStatus, lockStatus;
    Text distanceLabel;
    std::array<Text,5> weaponHeadings;
    Text emptySlot, countdownLabel, countdownTime;
    std::array<Text,4> inventoryCommands; // DROP and USE, split at their highlighted shortcuts.
    std::array<Text,8> systemNames;
    std::array<Text,7> modeNames;
    std::array<Text,6> mapCommands;
    std::array<std::uint8_t,4> blinkFrames;
    std::array<std::uint8_t,11> panelOpen, panelClose, panelNext;
    std::array<std::uint8_t,7> panelShift;
    struct ActiveArea {
        unsigned left,top,right,bottom;
        HudAction handler;
        vortex::input::PointerTrigger trigger;
    };
    std::vector<ActiveArea> sharedAreas, mapAreas, systemAreas, inventoryAreas, weaponAreas;
    std::array<std::array<std::uint8_t,45>,4> contrastRamps;
    HudScreen helmet;
    NormalPalette palette;
    std::array<Rgb,256> scrollPalette;
    DefeatGraphics defeat;
    std::array<std::uint8_t, visor_width * visor_height> visor_open; // 1 exposes the world.
    HudBank bank;
    std::array<HudGlyph, 44> glyphs;
    std::array<HudCursorRegion, 9> cursor_regions; // First matching rectangle wins.
    std::array<std::array<std::uint8_t, 16 * 16>, 9> cursors; // Row-major, zero transparent.
    std::array<std::array<std::uint8_t, 12>, 128> compass; // Heading columns, bottom row first.
    // C084h, 8FDEh and 9047h use these original index ramps for the six gauges.
    std::array<std::uint8_t, 5> gauge_colors, cell_low_colors;
    std::array<std::uint8_t, 17> cell_high_colors;
    using Portrait = std::array<std::uint8_t, portrait_size * portrait_size>;
    std::array<std::array<Portrait, 7>, 6> portraits; // F0–F5, row-major, original indices.

    static HudResources load(RscArchive& archive, const std::filesystem::path& reference_exe);
};
}
