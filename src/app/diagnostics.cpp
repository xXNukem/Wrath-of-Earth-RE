#include "app/diagnostics.h"

#include <SDL3/SDL.h>

#include <ctime>
#include <filesystem>
#include <memory>
#include <ostream>
#include <string_view>
#include <system_error>

namespace woe {
Diagnostics::Diagnostics(const std::filesystem::path& directory) {
    auto path = directory / "diagnostics.log";
    if (!directory.empty()) file_.open(path, std::ios::app);
    if (!file_.is_open()) {
        std::error_code error;
        path = std::filesystem::temp_directory_path(error) / "WrathOfEarthRE.log";
        if (!error) file_.open(path, std::ios::app);
    }
    const auto location = file_.is_open() ? path.u8string() : "unavailable";
    SDL_GetLogOutputFunction(&previous_, &userdata_);
    SDL_SetLogOutputFunction(write, this);
    SDL_Log("Wrath of Earth RE %s platform=%s SDL=%d time=%lld log=%s", WOE_VERSION,
            SDL_GetPlatform(), SDL_GetVersion(), static_cast<long long>(std::time(nullptr)),
            location.c_str());
#ifdef SDL_PLATFORM_WINDOWS
#ifdef WOE_GPU
    constexpr auto gpu = "ON";
#else
    constexpr auto gpu = "OFF";
#endif
    const auto* driver = SDL_GetHint(SDL_HINT_GPU_DRIVER);
    SDL_Log("Windows build=%s VORTEX_ENABLE_GPU=%s SDL_GPU_DRIVER=%s",
            WOE_CONFIGURATION, gpu, driver ? driver : "auto");
    const int count = SDL_GetNumGPUDrivers();
    SDL_Log("SDL_GPU compiled drivers=%d", count);
    for (int i = 0; i < count; ++i) SDL_Log("SDL_GPU driver[%d]=%s", i, SDL_GetGPUDriver(i));
#endif
}

Diagnostics::~Diagnostics() {
    SDL_SetLogOutputFunction(previous_, userdata_);
}

void SDLCALL Diagnostics::write(void* data, int category, SDL_LogPriority priority, const char* message) noexcept {
    // SDL serializes callbacks. Flush before forwarding in case startup aborts.
    auto& log = *static_cast<Diagnostics*>(data);
    if (log.file_.is_open()) log.file_ << message << std::endl;
    if (log.previous_) log.previous_(log.userdata_, category, priority, message);
}

Language system_language() {
    int count = 0;
    std::unique_ptr<SDL_Locale*, decltype(&SDL_free)> locales(SDL_GetPreferredLocales(&count), SDL_free);
    if (locales && count && locales.get()[0]->language &&
        std::string_view(locales.get()[0]->language) == "es") return Language::spanish;
    return Language::english;
}

void notify_error(const std::string& message, SDL_Window* window) {
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", message.c_str());
    if (!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Wrath of Earth RE", message.c_str(), window))
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_ShowSimpleMessageBox: %s", SDL_GetError());
}
}
