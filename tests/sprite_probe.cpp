#include "world/level.h"
#include "resources/rsc_archive.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    // The first record ends after one header, before its literal pixels.
    std::vector<std::uint8_t> table(395 * 4);
    table[4] = 1;
    try {
        woe::decode_sprites({0x40}, table);
        return 2;
    } catch (const std::runtime_error&) {}

    woe::RscArchive archive(argv[1]);
    constexpr unsigned counts[] = {395,366,443,373,299,347,474,412,349,320,401,159};
    for (unsigned number=1; number<12; ++number) {
        const auto level=woe::Level::load(archive,number,std::filesystem::file_size(argv[2]));
        if (level.sprites().size()!=counts[number]) return 3;
    }
    const auto level = woe::Level::load(archive, 0, std::filesystem::file_size(argv[2]));
    const auto sprites = level.sprites();
    if (sprites.size() != 395) return 3;
    std::ofstream out(argv[3], std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    for (auto index : {0, 184, 394})
        out.write(reinterpret_cast<const char*>(sprites[index].data()), sprites[index].size());
    out.close();
}
