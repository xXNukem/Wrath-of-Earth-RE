// Streams the native inventory and payloads to the local manifest verifier.
#include "resources/rsc_archive.h"
#include "probe_io.h"

#include <exception>
#include <iostream>

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    probe::binary_stdout();
    woe::RscArchive archive(argv[1]);
    for (const auto& entry : archive.entries()) {
        std::cout << entry.name << '\t' << entry.size << '\t' << entry.metadata
                  << '\t' << entry.offset << '\n';
        const auto bytes = archive.read(entry.name);
        probe::write_bytes(bytes);
    }
    return std::cout.flush() ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
