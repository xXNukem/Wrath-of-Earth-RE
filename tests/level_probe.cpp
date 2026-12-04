#include "resources/level.h"
#include "resources/rsc_archive.h"

#include <iostream>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc, char** argv) try {
    if (argc != 4) return 2;
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    woe::RscArchive archive(argv[1]);
    const auto level = woe::Level::load(archive, std::stoul(argv[2]), std::stoull(argv[3]));
    std::cout << level.decoded().size() << '\n';
    const auto& decoded = level.decoded();
    std::cout.write(reinterpret_cast<const char*>(decoded.data()), decoded.size());
    for (unsigned plane = 0; plane < 10; ++plane)
        for (unsigned y = 0; y < 128; ++y)
            for (unsigned x = 0; x < 128; ++x)
                std::cout.put(static_cast<char>(level.attribute(x, y, plane)));
    for (unsigned slot = 0; slot < 256; ++slot) {
        const auto ref = level.library_offset(slot);
        std::cout << (ref ? std::to_string(*ref) : "-") << '\n';
    }
    std::cout.write(reinterpret_cast<const char*>(level.resource().data()), level.resource().size());
    return std::cout ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
