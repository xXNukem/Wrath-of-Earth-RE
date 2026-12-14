#pragma once
#include "resources/normal_palette.h"
#include "localization/art.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace woe {
// One resident indexed VGA page. Movie records address individual VGA planes.
// Scrolling records replace the oldest row and advance the display start.
class CampaignStrip {
public:
    static constexpr int width=320,height=240;
    CampaignStrip(std::vector<std::uint8_t> bytes,bool scroll,const std::array<Rgb,256>& palette,
                  localization::ScrollRows labels = {});
    bool next();
    const auto& indices() const { return indices_; }
    const auto& colors() const { return colors_; }
    unsigned first_row() const { return row_; }
    bool palette_changed() const { return paletteChanged_; }
private:
    std::vector<std::uint8_t> bytes_,indices_;
    std::array<std::uint32_t,256> colors_;
    std::size_t cursor_{},end_{};
    bool scroll_,paletteChanged_{},finished_{};
    localization::ScrollRows labels_;
    unsigned line_{}, row_{};
    bool next_row();
    void read_movie_frame();
    std::uint8_t byte();
    unsigned word();
};
}
