#include "resources/menu_art.h"

#include "localization/font.h"
#include "resources/defeat_page.h"
#include "resources/dos_data.h"
#include "resources/normal_palette.h"
#include "resources/rsc_archive.h"

#include <vortex/core/graphics/indexed_blit.h>
#include <vortex/core/graphics/indexed_material.h>
#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/graphics/pixel_canvas.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace woe {
MenuBounds menu_bounds(MenuPage page,int rows) {
    switch (page) {
    case MenuPage::suits: return {102,21,116};
    case MenuPage::difficulty: return {14,21,116};
    case MenuPage::title: return {78,21,164};
    default: return {42,(240-22*rows)/2,236};
    }
}

MenuArt::MenuArt(RscArchive& archive, const std::filesystem::path& executable, const Cursor& cursor)
    : cursor_(cursor), setup_(archive.read("N_SETUP.DRV", 0, 0x442d)), title_(title_page(archive)),
      suits_(archive.read("WC",0,0x4000)), difficulty_(archive.read("M1",0,0xb000)), pixels_(320 * 240) {
    if (setup_.size() != 0x442d) throw std::runtime_error("Incomplete menu resources");
    for (unsigned i = 0; i < 44; ++i) {
        const auto width = setup_[0x1971 + i];
        if (!width || width > 13) throw std::runtime_error("Invalid menu font width");
    }
    std::ifstream exe(executable, std::ios::binary);
    const auto ramp = [&](auto& colors, unsigned offset, unsigned first, unsigned end) {
        exe.seekg(dos_data::fs_base + offset);
        for (auto i = first; i < end; ++i) {
            Rgb color{};
            if (!exe.read(reinterpret_cast<char*>(color.data()), 3))
                throw std::runtime_error("Incomplete menu palette");
            colors[i] = dac_pixel(color);
        }
    };
    palette_.fill(dac_pixel({}));
    ramp(palette_,0x1e03, 1, 16);
    ramp(palette_,0x19cf, 16, 96);
    ramp(palette_,0x184f, 128, 256);
    difficultyPalette_ = palette_;
    ramp(difficultyPalette_,0x1abf,16,112);
}

const std::vector<std::uint32_t>& MenuArt::draw(const std::vector<std::string>& labels,
                                               std::size_t selected, MenuPage page, int cursorX, int cursorY) {
    page_ = title_;
    vortex::IndexedCanvas canvas({0,0,320,240}, page_);
    const auto* translation = setup_.data() + 0x432d;
    const vortex::TextCanvas<std::uint8_t> text{page_.data(),320,240,320,nullptr,0,translation};
    const auto bounds = menu_bounds(page,int(labels.size()));
    const int left = bounds.x, firstY = bounds.y;
    const int cut = 236 - bounds.width;
    if (page == MenuPage::list) canvas.fill(0,0,320,240,0);
    if (page == MenuPage::suits) draw_suits(page_,suits_,selected == 1);
    if (page == MenuPage::difficulty) draw_difficulty(page_,difficulty_,unsigned(selected));
    for (std::size_t row = 0; row < labels.size(); ++row) {
        const int y = firstY + 22 * int(row);
        const auto* strip = setup_.data() + (row == selected ? 0x199d : 0x2de5);
        const auto copy = [&](int start, int width, int dest) {
            if (!vortex::blitIndexed(strip,236,22,236,{start,0,width,22},page_.data(),320,240,320,
                                     {dest,y-1,width,22},-1,{false,false,translation}))
                throw std::runtime_error("Menu strip composition failed");
        };
        copy(0,40,left);
        copy(40 + cut,196 - cut,left + 40);
        const auto run = localization::menu_run(setup_,labels[row]);
        vortex::TextLayout layout{left+16,y+4,12,left+231-cut};
        // Preserve the DOS scale for ordinary labels. Only custom names
        // or unusually long device bindings may exceed a complete strip.
        layout.columnScale = run.fit(bounds.width-21);
        text.draw(run,layout);
    }
    canvas.image(cursor_.data(),16,16,cursorX-6,cursorY-6,0);
    const auto& palette = page == MenuPage::difficulty ? difficultyPalette_ : palette_;
    vortex::IndexedMaterial{page_.data(),320,240,palette.data()}.write(pixels_.data(),320);
    return pixels_;
}
}
