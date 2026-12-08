#include "world/level.h"
#include "resources/normal_palette.h"
#include "resources/rsc_archive.h"
#include "resources/texture_library.h"

#include <iostream>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

template<class Bytes>
void write_bytes(const Bytes& bytes) {
    std::cout.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

int main(int argc, char** argv) try {
    if (argc != 5) return 2;
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    woe::RscArchive archive(argv[1]);
    woe::TextureLibrary library(argv[2]);
    const unsigned number = std::stoul(argv[4]);
    const auto level = woe::Level::load(archive, number, library.size());
    const auto palette = woe::NormalPalette::load(archive, argv[3]);
    for (unsigned i = 0; i < 256; ++i) write_bytes(palette.dac[i]);
    for (unsigned i = 0; i < 256; ++i) write_bytes(palette.rgb8(i));
    for (unsigned slot = 0; slot < 256; ++slot) {
        const auto texture = library.read(level.library_offset(slot));
        std::cout.put(texture ? 1 : 0);
        if (!texture || number != 0) continue;
        write_bytes(texture->indices);
        for (unsigned y = 0; y < 64; ++y)
            for (unsigned x = 0; x < 64; ++x)
                std::cout.put(static_cast<char>(texture->wall(x, y)));
        for (unsigned di = 0; di < 64; ++di)
            for (unsigned si = 0; si < 64; ++si)
                std::cout.put(static_cast<char>(texture->plane((si << 10) | 1023, (di << 10) | 511)));
    }
    return std::cout ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
