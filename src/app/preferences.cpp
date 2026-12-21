#include "app/preferences.h"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <vector>
#include <stdexcept>
#include <string>

namespace woe {
bool Preferences::load(const std::filesystem::path& path) {
    std::ifstream in(path);
    Preferences p;
    std::string magic;
    if (!(in >> magic >> p.music >> p.effects >> p.scale >> p.sensitivity >> p.fullscreen >> p.intro
             >> p.gpu >> p.difficulty >> p.female) || (magic != "WOE1" && magic != "WOE2" && magic != "WOE3" && magic != "WOE4" && magic != "WOE5") ||
        p.music < 0 || p.music > 10 || p.effects < 0 || p.effects > 10 ||
        (magic == "WOE1" && (p.scale < 1 || p.scale > 5)) || p.sensitivity < 1 || p.sensitivity > 20 ||
        p.difficulty < 1 || p.difficulty > 3) return false;
    const bool extended = magic != "WOE1";
    if (extended && !(in >> p.aspect >> p.fov >> p.automatic >> p.vsync >> p.helmetFrame >> p.modern))
        return false;
    const auto read = [&](std::vector<int>& keys) {
        for (auto& key : keys) if (!(in >> key)) return false;
        return true;
    };
    std::vector<int> classic(Bindings::size()), modern(Bindings::size());
    if (!p.valid() || !read(classic) || !p.bindings.restore(classic) || (extended && !read(modern))) return false;
    p.select(language);
    if (magic == "WOE3" || magic == "WOE4" || magic == "WOE5") {
        std::string code;
        if (!(in >> code >> p.subtitles) || (code != "en" && code != "es")) return false;
        p.language = code == "es" ? Language::spanish : Language::english;
    }
    if (magic == "WOE4" || magic == "WOE5") {
        std::vector<int> instruments(p.modernBindings.count() - Bindings::size());
        if (!read(instruments)) return false;
        modern.insert(modern.end(), instruments.begin(), instruments.end());
    }
    if (magic == "WOE5" && !(in >> p.dynamicLighting)) return false;
    if (extended && !p.modernBindings.restore(modern)) return false;
    in >> std::ws;
    if (!in.eof()) return false;
    *this = p;
    return true;
}

void Preferences::store(const std::filesystem::path& path) const {
    auto tmp = path;
    tmp += ".tmp";
    std::ofstream out(tmp);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << "WOE5 " << music << ' ' << effects << ' ' << scale << ' ' << sensitivity << ' '
        << fullscreen << ' ' << intro << ' ' << gpu << ' ' << difficulty << ' ' << female << '\n';
    out << aspect << ' ' << fov << ' ' << automatic << ' ' << vsync << ' ' << helmetFrame << ' ' << modern << '\n';
    for (const auto* profile : {&bindings,&modernBindings})
        for (std::size_t i = 0; i < Bindings::size(); ++i) out << profile->code(i) << '\n';
    out << (language == Language::spanish ? "es " : "en ") << subtitles << '\n';
    for (auto row = Bindings::size(); row < modernBindings.count(); ++row)
        out << modernBindings.code(row) << '\n';
    out << savedLighting.value_or(dynamicLighting) << '\n';
    out.close();
    std::filesystem::rename(tmp,path);
}
}
