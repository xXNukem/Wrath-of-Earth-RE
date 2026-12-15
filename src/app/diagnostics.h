#pragma once

#include "localization/catalog.h"

#include <SDL3/SDL_log.h>

#include <filesystem>
#include <fstream>
#include <string>

struct SDL_Window;

namespace woe {
// One main-thread owner per process. Restore the previous SDL log sink before shutdown.
class Diagnostics {
public:
    explicit Diagnostics(const std::filesystem::path& directory);
    ~Diagnostics();
    Diagnostics(const Diagnostics&) = delete;
    Diagnostics& operator=(const Diagnostics&) = delete;
private:
    std::ofstream file_;
    SDL_LogOutputFunction previous_{};
    void* userdata_{};
    static void SDLCALL write(void*, int, SDL_LogPriority, const char*) noexcept;
};

Language system_language();
void notify_error(const std::string& message, SDL_Window* window = nullptr);
}
