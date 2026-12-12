#pragma once
#include <stdexcept>
#ifdef WOE_GPU
#include <SDL3/SDL_init.h>
#endif

// CPU reference cases need no video device. An explicitly requested Metal
// case must reach the device even if this executable was built without it.
class TestVideo {
public:
    explicit TestVideo(bool metal) : active_(metal) {
        if (!active_) return;
#ifdef WOE_GPU
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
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
