#include "resources/hud_resources.h"
#include "resources/dos_data.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace woe {
namespace {
using dos_data::fs_base;

void read_setup_graphics(RscArchive& archive, HudResources& hud) {
    const auto setup = archive.read("N_SETUP.DRV", 0, 0x10000);
    constexpr unsigned glyphs = 0xde63, widths = 0xe1d3;
    if (setup.size() < 0xe1ff + hud.panels.size()*10)
        throw std::runtime_error("Incomplete N_SETUP HUD graphics");
    for (unsigned i = 0; i < hud.glyphs.size(); ++i) {
        auto& glyph = hud.glyphs[i];
        glyph.width = setup[widths + i];
        if (!glyph.width || glyph.width > 4) throw std::runtime_error("Invalid HUD glyph width");
        std::copy_n(setup.begin() + glyphs + 20*i, 20, glyph.columns.begin());
    }

    constexpr unsigned cursor_base = 0xb282; // GS destination in N_SETUP:F171h.
    for (unsigned i = 0; i < hud.cursor_regions.size(); ++i) {
        const unsigned pos = 0x536f + 12*i;
        const auto address = dos_data::dword(setup, pos + 8);
        if (address < cursor_base || (address-cursor_base) % 256 ||
            (address-cursor_base) / 256 >= hud.cursors.size())
            throw std::runtime_error("Invalid HUD cursor pointer");
        auto& region = hud.cursor_regions[i];
        region = {dos_data::word(setup, pos), dos_data::word(setup, pos + 2),
                  dos_data::word(setup, pos + 4), dos_data::word(setup, pos + 6),
                  (address - cursor_base) / 256};
        if (region.left > region.right || region.top > region.bottom ||
            region.right >= HudScreen::width || region.bottom >= HudScreen::height)
            throw std::runtime_error("Invalid HUD cursor rectangle");
        // 225Eh reads four neighboring bytes per scanline in each VGA plane.
        for (unsigned y = 0; y < 16; ++y)
            for (unsigned x = 0; x < 16; ++x)
                hud.cursors[i][16*y+x] = setup[0x53db + 256*i + 64*(x%4) + 4*y + x/4];
    }
    for (unsigned i=0; i<hud.panels.size(); ++i) {
        const auto* record=setup.data()+0xe1ff+10*i;
        hud.panels[i]={record[6],record[7],record[8],record[9],record[1]!=0,record[0]};
    }
    for (unsigned i = 0; i < hud.compass.size(); ++i)
        std::copy_n(setup.begin() + 0x5cdb + 12*i, 12, hud.compass[i].begin());
}

template<std::size_t N>
void read_table(std::ifstream& exe, std::array<std::uint8_t, N>& bytes,
                const char* error = "Incomplete WOE.EXE gauge colors") {
    if (!exe.read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
        throw std::runtime_error(error);
}

std::uint16_t read_offset(std::ifstream& exe, const char* error) {
    std::array<std::uint8_t, 2> bytes;
    read_table(exe, bytes, error);
    return dos_data::word(bytes, 0);
}

void read_colors(std::ifstream& exe, HudResources& hud) {
    exe.seekg(fs_base + 0x53a6); // Contiguous gauge ramps at 53A6h, 53ABh and 53BCh.
    read_table(exe, hud.gauge_colors);
    read_table(exe, hud.cell_high_colors);
    read_table(exe, hud.cell_low_colors);

    exe.seekg(fs_base + 0x181d);
    for (auto& offset : hud.defeat.frames)
        offset = read_offset(exe, "Incomplete DE frame directory");
    // 0910h and 092Eh install the WO and DE colors in one VGA palette.
    auto* defeatPalette=reinterpret_cast<char*>(&hud.defeat.palette);
    exe.seekg(fs_base + 0x184f);
    if (!exe.read(defeatPalette + 0x180, 0x180)) throw std::runtime_error("Incomplete DE palette");
    exe.seekg(fs_base + 0x1bdc);
    if (!exe.read(defeatPalette+0x33,0xa0)) throw std::runtime_error("Incomplete DE palette");
    exe.seekg(fs_base + 0xa1); // DAC uploaded by 4D2Ch before each scroll.
    if (!exe.read(reinterpret_cast<char*>(hud.scrollPalette.data()),768))
        throw std::runtime_error("Incomplete campaign scroll palette");
    for (unsigned i=0;i<hud.contrastRamps.size();++i) {
        exe.seekg(fs_base + 0x1dce + 2*i);
        const auto offset = read_offset(exe, "Incomplete contrast directory");
        exe.seekg(fs_base + offset);
        read_table(exe, hud.contrastRamps[i]);
    }
}

void read_active_areas(std::ifstream& exe, HudResources& hud) {
    auto areas=[&](unsigned address, auto& output, unsigned count) {
        exe.seekg(fs_base + address);
        for (unsigned i=0;i<count;++i) {
            std::array<std::uint8_t,12> record;
            read_table(exe, record);
            vortex::input::PointerTrigger trigger;
            trigger.releaseOnly=record[10]!=0;
            if (record[11]!=255) trigger.event=record[11];
            output.push_back({dos_data::word(record, 0), dos_data::word(record, 2),
                              dos_data::word(record, 4), dos_data::word(record, 6),
                              static_cast<HudAction>(dos_data::word(record, 8)), trigger});
        }
    };
    areas(0x1d2b,hud.sharedAreas,12);
    areas(0x4f71,hud.inventoryAreas,12);
    areas(0x4eb9,hud.weaponAreas,7);
    areas(0x4f0f,hud.systemAreas,8);
    areas(0x4e4b,hud.mapAreas,9);
}

// Strings contain glyph IDs, FDh spacing and an FFh terminator.
// Keep the coordinate templates intact.
void read_labels(std::ifstream& exe, HudResources& hud) {
    auto label = [&](unsigned address) {
        exe.seekg(fs_base + address);
        HudResources::Text result;
        for (int i=0; i<128; ++i) {
            const int c=exe.get();
            if (c==255) return result;
            if (!dos_data::text_code(c)) throw std::runtime_error("Invalid HUD text resource");
            result.push_back(static_cast<std::uint8_t>(c));
        }
        throw std::runtime_error("Unterminated HUD text resource");
    };
    auto labels=[&](unsigned directory, auto& names) {
        for (unsigned i=0;i<names.size();++i) {
            exe.seekg(fs_base + directory+2*i);
            names[i] = label(read_offset(exe, "Incomplete HUD label directory"));
        }
    };
    labels(0x5011,hud.modeNames);
    labels(0x532b,hud.systemNames);
    hud.distanceLabel=label(0x50ef);
    hud.weaponHeadings={label(0x51a4),label(0x51aa),label(0x51b3),label(0x51bf),label(0x51cd)};
    hud.lockStatus={label(0x50df),label(0x50e7)};
    hud.armingStatus={label(0x50cf),label(0x50d6)};
    hud.modeLabel=label(0x53eb);
    hud.countdownLabel=label(0x4e3);
    hud.countdownTime=label(0x4ed);
    hud.emptySlot=label(0x52b1);
    hud.inventoryCommands={label(0x52ad),label(0x52a6),label(0x52af),label(0x52aa)};
    hud.xLabel=label(0x507d);
    hud.yLabel=label(0x5086);
    hud.radiusLabel=label(0x53f0);
    if (hud.xLabel.size()<4 || hud.yLabel.size()<4 || hud.radiusLabel.empty())
        throw std::runtime_error("Invalid numeric HUD template");
    hud.hostileLabel=label(0x509d);
    hud.friendlyLabel=label(0x50a5);
    unsigned i=0;
    for (auto address : {0x50bc,0x50ae,0x50be,0x50b3,0x50c0,0x50b7})
        hud.mapCommands[i++]=label(address);
}

void read_animation_tables(std::ifstream& exe, HudResources& hud) {
    exe.seekg(fs_base + 0x4d35);
    read_table(exe, hud.panelOpen);
    read_table(exe, hud.panelClose);
    exe.seekg(fs_base + 0x57a8);
    read_table(exe, hud.panelNext);
    exe.seekg(fs_base + 0x4d14);
    read_table(exe, hud.panelShift);
    for (const auto* table:{&hud.panelOpen,&hud.panelClose,&hud.panelNext})
        for (auto v:*table) if (v>=11) throw std::runtime_error("Invalid HUD panel phase");
    for (auto shift:hud.panelShift) if (shift>8) throw std::runtime_error("Invalid HUD panel height");
    exe.seekg(fs_base + 0x2ba6);
    read_table(exe, hud.blinkFrames);
    if (std::any_of(hud.blinkFrames.begin(),hud.blinkFrames.end(),[](auto n){return n>=7;}))
        throw std::runtime_error("Invalid HUD portrait sequence");
}

void read_portraits(RscArchive& archive, HudResources& hud) {
    constexpr unsigned side = HudResources::portrait_size;
    for (unsigned i = 0; i < hud.portraits.size(); ++i) {
        auto& frames = hud.portraits[i];
        const auto size = frames.size() * side * side;
        const auto bytes = archive.read("F" + std::to_string(i), 0, size + 1);
        if (bytes.size() != size) throw std::runtime_error("Invalid HUD portrait bank size");
        unsigned src = 0;
        for (auto& frame : frames)
            for (unsigned plane = 0; plane < 4; ++plane)
                for (unsigned x = plane; x < side; x += 4)
                    for (unsigned y = 0; y < side; ++y)
                        frame[y*side+x] = bytes[src++];
    }
}
}

HudResources HudResources::load(RscArchive& archive, const std::filesystem::path& reference_exe) {
    HudResources hud;
    hud.helmet = HudScreen::load(archive, "H4.PCX");
    hud.palette = NormalPalette::from_screen(hud.helmet.file_palette, reference_exe);
    for (int y = 0; y < visor_height; ++y)
        for (int x = 0; x < visor_width; ++x)
            hud.visor_open[y*visor_width+x] =
                hud.helmet.indices[(visor_y+y)*HudScreen::width+visor_x+x] == 0xff;

    hud.bank = HudBank::load(archive);
    read_setup_graphics(archive, hud);
    std::ifstream exe(reference_exe, std::ios::binary);
    read_colors(exe, hud);
    read_active_areas(exe, hud);
    read_labels(exe, hud);
    read_animation_tables(exe, hud);
    read_portraits(archive, hud);
    return hud;
}
}
