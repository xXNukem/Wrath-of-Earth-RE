#pragma once

#include "app/bindings.h"
#include "localization/catalog.h"
#include "app/video_settings.h"

#include <filesystem>
#include <optional>

namespace woe {
struct Preferences : VideoSettings {
    Bindings bindings = Bindings::interactive();
    Bindings modernBindings = Bindings::modern();
    bool modern{};
    Language language = Language::english;
    bool subtitles{};
    // Preserve the saved value while a command-line preview is active.
    std::optional<bool> savedLighting;
    void select(Language value) {
        if (language == value) return;
        language = value;
        subtitles = value == Language::spanish;
    }
    Bindings& active() { return modern ? modernBindings : bindings; }
    int music = 10, effects = 10, sensitivity = 10;
    bool intro = true;
    unsigned difficulty = 1;
    bool female{};

    // Invalid settings leave the caller's defaults intact.
    bool load(const std::filesystem::path&);
    void store(const std::filesystem::path&) const;
};
}
