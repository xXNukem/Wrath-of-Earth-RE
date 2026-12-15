#include "app/original_files.h"

#include <SDL3/SDL_log.h>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace woe {
namespace fs = std::filesystem;
namespace {
constexpr const char* required[] = {"WOE.EXE", "WOE.RSC", "WOE.LIB"};
}

OriginalFiles locate_original(fs::path base, const fs::path& development) {
    if (!base.is_absolute() || (!development.empty() && !development.is_absolute()))
        throw std::invalid_argument("Expected absolute resource paths");

    base = base.lexically_normal();
    if (!base.has_filename()) base = base.parent_path();
    // SDL normally returns Contents/Resources. Also handle the bundle itself
    // and an executable directory supplied by a development launcher.
    if ((base.filename() == "Resources" || base.filename() == "MacOS") &&
        base.parent_path().filename() == "Contents" && base.parent_path().parent_path().extension() == ".app")
        base = base.parent_path().parent_path();
    if (base.extension() == ".app") base = base.parent_path();

    std::vector<fs::path> candidates{base, base / "original"};
    if (!development.empty() && development != candidates.back()) candidates.push_back(development);
    OriginalFiles best;
    for (const auto& directory : candidates) {
        OriginalFiles files{directory, {}};
        for (const auto* name : required) {
            const auto path = directory / name;
            std::error_code error;
            const bool readable = fs::is_regular_file(path, error) && std::ifstream(path, std::ios::binary);
            SDL_Log("Resource %s [%s]", path.u8string().c_str(), readable ? "ok" : "missing or unreadable");
            if (!readable) files.missing.emplace_back(name);
        }
        if (files.missing.empty()) return files;
        if (best.directory.empty() || files.missing.size() < best.missing.size()) best = std::move(files);
    }
    return best;
}

bool OriginalFiles::contains(const fs::path& file) const {
    if (!fs::exists(file)) return false;
    for (const auto* name : required)
        if (fs::equivalent(file, directory / name)) return true;
    return false;
}

std::string OriginalFiles::instructions(Language language) const {
    const bool spanish = language == Language::spanish;
    std::string message = spanish ? "No se encuentran o no se pueden leer estos archivos originales"
                                  : "These original files are missing or unreadable";
    for (const auto& name : missing) message += "\n" + name;
    message += spanish ? "\n\nCopia WOE.EXE, WOE.RSC y WOE.LIB de la misma instalación de DOS a\n"
                       : "\n\nCopy WOE.EXE, WOE.RSC and WOE.LIB from the same DOS installation to\n";
    message += directory.u8string();
    message += spanish ? "\n\nConserva las mayúsculas y vuelve a iniciar el juego."
                       : "\n\nKeep the uppercase names and restart the game.";
    return message;
}
}
