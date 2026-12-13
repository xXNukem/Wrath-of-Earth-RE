#include "world/level.h"
#include "resources/rsc_archive.h"
#include "probe_io.h"

#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) try {
    if (argc != 4) return 2;
    probe::binary_stdout();
    woe::RscArchive archive(argv[1]);
    const auto level = woe::Level::load(archive, probe::level_number(argv[2]), std::stoull(argv[3]));
    std::cout << level.decoded().size() << '\n';
    const auto& decoded = level.decoded();
    probe::write_bytes(decoded);
    for (unsigned plane = 0; plane < 10; ++plane)
        for (unsigned y = 0; y < 128; ++y)
            for (unsigned x = 0; x < 128; ++x)
                std::cout.put(static_cast<char>(level.attribute(x, y, plane)));
    for (unsigned slot = 0; slot < 256; ++slot) {
        const auto ref = level.library_offset(slot);
        std::cout << (ref ? std::to_string(*ref) : "-") << '\n';
    }
    probe::write_bytes(level.resource());
    return std::cout.flush() ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
