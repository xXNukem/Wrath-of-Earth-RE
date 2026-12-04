// Streams the native inventory and payloads to the local manifest verifier.
#include "resources/rsc_archive.h"

#include <iostream>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    woe::RscArchive archive(argv[1]);
    for (const auto& entry : archive.entries()) {
        std::cout << entry.name << '\t' << entry.size << '\t' << entry.metadata
                  << '\t' << entry.offset << '\n';
        const auto bytes = archive.read(entry.name);
        std::cout.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }
    return std::cout ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
