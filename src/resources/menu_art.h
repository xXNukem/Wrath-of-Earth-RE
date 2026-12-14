#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace woe {
class RscArchive;

// 4058h title page and 3F18h menu strips, in 320 x 240 logical coordinates.
enum class MenuPage { title, suits, difficulty, list };
struct MenuBounds { int x,y,width; };
MenuBounds menu_bounds(MenuPage page,int rows);

class MenuArt {
public:
    using Cursor = std::array<std::uint8_t,16*16>;
    MenuArt(RscArchive&, const std::filesystem::path& executable, const Cursor&);
    const std::vector<std::uint32_t>& draw(const std::vector<std::string>& labels, std::size_t selected,
                                            MenuPage page, int x = 159, int y = 119);
private:
    Cursor cursor_;
    std::vector<std::uint8_t> setup_, title_, page_, suits_, difficulty_;
    std::array<std::uint32_t,256> palette_{}, difficultyPalette_{};
    std::vector<std::uint32_t> pixels_;
};
}
