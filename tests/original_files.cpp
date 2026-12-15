#include "app/original_files.h"
#include "test_check.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {
namespace fs = std::filesystem;
using woe_test::require;

struct Fixture {
    fs::path root = fs::temp_directory_path() /
        fs::u8path("WoE prueba ñ 東京 " + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Fixture() { require(fs::create_directory(root), "Could not create fixture"); }
    ~Fixture() {
        std::error_code ignored;
        fs::remove_all(root, ignored);
    }
};

void supply(const fs::path& directory, const char* name) {
    fs::create_directories(directory);
    require(bool(std::ofstream(directory / name) << "fixture"), "Could not write fixture");
}
}

int main() try {
    const auto cwd = fs::current_path();
    const Fixture fixture;
    const auto& base = fixture.root;
    const auto legacy = base / "original";
    const auto development = base / "project" / "original";
    const auto bundle = base / "Wrath of Earth RE.app";
    const auto resources = bundle / "Contents" / "Resources";
    const auto binary = bundle / "Contents" / "MacOS";
    for (const auto* name : {"WOE.EXE", "WOE.RSC", "WOE.LIB"}) {
        supply(resources, name);
        supply(binary, name);
        supply(development, name);
    }
    const auto none = woe::locate_original(resources / "");
    require(none.directory == base && none.missing.size() == 3, "Searched inside the bundle");
    supply(base, "WOE.RSC");
    supply(legacy, "WOE.EXE");
    supply(legacy, "WOE.LIB");
    fs::create_directory(legacy / "WOE.RSC");
    const auto partial = woe::locate_original(binary);
    require(partial.directory == legacy && partial.missing == std::vector<std::string>{"WOE.RSC"},
            "Mixed installations or accepted a directory");
    const auto spanish = partial.instructions(woe::Language::spanish);
    require(spanish.find(legacy.u8string()) != std::string::npos && spanish.find("Copia") != std::string::npos &&
            spanish.find("WOE.RSC") != std::string::npos, "Missing Spanish repair instructions");
    require(none.instructions(woe::Language::english).find("Copy") != std::string::npos,
            "Missing English repair instructions");
    require(woe::locate_original(base, development).directory == development, "Out-of-tree development");
    fs::remove(legacy / "WOE.RSC");
    supply(legacy, "WOE.RSC");
    require(woe::locate_original(bundle, development).directory == legacy, "Lost original/ priority");
    supply(base, "WOE.EXE");
    supply(base, "WOE.LIB");
    for (const auto& path : {base, binary, resources, bundle}) {
        const auto files = woe::locate_original(path / "", development);
        require(files.directory == base && files.missing.empty(), "Adjacent files must win");
        require(files.contains(base / "WOE.LIB") && !files.contains(base / "capture.bmp"),
                "Capture protection");
    }
    require(fs::current_path() == cwd && fs::file_size(base / "WOE.RSC") == 7, "Side effect of lookup");
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
