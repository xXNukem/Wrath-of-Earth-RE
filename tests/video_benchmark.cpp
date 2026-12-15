#include "app/launch.h"
#include "app/play_level.h"
#include "app/video.h"
#include "play_fixture.h"
#include "test_check.h"

#include <SDL3/SDL.h>
#include <vortex/gpu/presenter.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

// Wall times include submission and any queue backpressure. Drain only at
// batch boundaries so the GPU can overlap work as in the actual game.
void measure(const std::filesystem::path& directory, bool gpu, int scale, bool display) {
    woe::VideoSettings settings;
    settings.aspect = 1;
    settings.scale = scale;
    settings.vsync = false;
    settings.gpu = gpu;
    woe::Video video({}, settings);
    woe::Helmet helmet(directory, video.view());
    woe::PlaySession session(directory);
    woe::PlayLevel level(directory, 0, {}, 4, 1, session, helmet.shared_bank());
    auto& hud = woe_test::attach_hud(level, session, helmet.resources());
    hud.state.shades = &level.assets.shade_tables;
    video.start(level, settings, false);
    woe_test::require(video.gpu() == gpu, "Unexpected scene backend");
    auto* device = vortex::gpu::presenterDevice(video.renderer());
    const auto pose = level.simulation.pose();
    const auto forward = level.assets.camera.direction(pose.heading);
    std::vector<std::uint32_t> pixels;
    constexpr int frames = 100;
    std::array<double, 3> samples{};
    for (int batch = -1; batch < int(samples.size()); ++batch) {
        double scene = 0, overlay = 0, present = 0;
        const auto start = SDL_GetTicksNS();
        for (int i = 0; i < (batch < 0 ? 15 : frames); ++i) {
            SDL_PumpEvents();
            const auto t0 = SDL_GetTicksNS();
            auto* target = gpu ? video.output().beginGpu() : nullptr;
            if (gpu) {
                check(target != nullptr);
                level.scene.render_gpu(video.world(), pose);
            } else {
                level.scene.render_into(pixels, pose, woe::Shading::original_static, 0);
            }
            const auto t1 = SDL_GetTicksNS();
            helmet.update(level.assets.level, pose, forward, 0, i, hud.state);
            const std::vector<std::uint32_t>* upload = nullptr;
            if (gpu) check(helmet.compose(video.overlay(), video.world(), target));
            else upload = &helmet.compose(pixels);
            const auto t2 = SDL_GetTicksNS();
            if (display) check(video.output().present(upload, nullptr, std::nullopt));
            scene += double(t1 - t0);
            overlay += double(t2 - t1);
            present += double(SDL_GetTicksNS() - t2);
        }
        check(SDL_FlushRenderer(video.renderer()));
        if (device) check(SDL_WaitForGPUIdle(device));
        if (batch < 0) continue;
        constexpr double divisor = frames * 1e6;
        samples[batch] = double(SDL_GetTicksNS() - start) / divisor;
        std::cout << (gpu ? SDL_GetGPUDeviceDriver(device) : "CPU") << ' ' << video.width() << 'x'
                  << video.height() << " display=" << display << " vsync=" << settings.vsync
                  << " scene=" << scene / divisor
                  << " hud=" << overlay / divisor << " present=" << present / divisor
                  << " total=" << samples[batch] << " ms\n";
    }
    std::sort(samples.begin(), samples.end());
    std::cout << "median=" << samples[1] << " ms\n";
}
}

int main(int argc, char** argv) try {
    const bool display = argc == 2;
    woe_test::require(display || (argc == 3 && std::string_view(argv[2]) == "--no-present"),
                      "Usage: video_benchmark <original directory> [--no-present]");
    check(SDL_Init(SDL_INIT_VIDEO));
    for (int scale : {2, 4, 6})
        for (bool gpu : {false, true}) measure(std::filesystem::u8path(argv[1]), gpu, scale, display);
    SDL_Quit();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    SDL_Quit();
    return 1;
}
