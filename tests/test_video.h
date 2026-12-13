#pragma once
#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string_view>

#ifdef WOE_GPU
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>

namespace woe_test {
// Query SDL only after the call has returned and only on failure.
inline void require_sdl(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}
}
#endif

namespace woe_test {
inline std::uint64_t frame_pixel_count(int width, int height) {
    if (width <= 0 || height <= 0) throw std::invalid_argument("Invalid test frame dimensions");
    return std::uint64_t(width) * std::uint64_t(height);
}
}

// CPU reference cases need no video device. An explicitly requested Metal
// case must reach the device even if this executable was built without it.
class TestVideo {
public:
    explicit TestVideo(bool metal) : active_(metal) {
        if (!active_) return;
#ifdef WOE_GPU
        woe_test::require_sdl(SDL_InitSubSystem(SDL_INIT_VIDEO));
#else
        throw std::runtime_error("Metal case requires a GPU-enabled build");
#endif
    }
    ~TestVideo() {
#ifdef WOE_GPU
        if (active_) SDL_QuitSubSystem(SDL_INIT_VIDEO);
#endif
    }
    TestVideo(const TestVideo&)=delete;
    TestVideo& operator=(const TestVideo&)=delete;
private:
    bool active_;
};

namespace woe_test {
// Each HUD case keeps the SDL video subsystem active when requested across the five DOS comparison scales.
template<class Verify>
int verify_hud_scales(std::string_view target, Verify verify) try {
    const bool metal = target == "metal";
    const TestVideo video(metal);
    for (int scale = 1; scale <= 5; ++scale) verify(scale, metal);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
} // namespace woe_test
