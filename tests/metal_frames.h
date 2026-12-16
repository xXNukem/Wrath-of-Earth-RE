#pragma once
#include "render/helmet.h"
#include "render/level_renderer.h"
#include "test_video.h"
#include <SDL3/SDL_gpu.h>
#include <vortex/gpu/copy_pass.h>
#include <vortex/gpu/scene_renderer.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

struct MetalFrames {
    std::unique_ptr<SDL_GPUDevice, decltype(&SDL_DestroyGPUDevice)> device{
        SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV,
                            false, nullptr), SDL_DestroyGPUDevice};
    using Target = vortex::gpu::SceneRenderer;
    Target world{device.get(), SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    Target screen{device.get(), SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    vortex::gpu::OverlayPass overlay{device.get()};
    const std::uint64_t capacity;
    SDL_GPUTransferBuffer* transfer{};

    explicit MetalFrames(const woe::Helmet& helmet)
        : capacity(woe_test::frame_pixel_count(helmet.width(), helmet.height())) {
        using woe_test::require_sdl;
        require_sdl(bool(device));
        require_sdl(world.resize(woe::scene_width, woe::scene_height));
        require_sdl(screen.resize(helmet.width(), helmet.height()));
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        if (capacity > UINT32_MAX / 4) throw std::invalid_argument("Test frame exceeds Metal transfer limit");
        info.size = static_cast<Uint32>(4 * capacity);
        transfer = SDL_CreateGPUTransferBuffer(device.get(), &info);
        require_sdl(transfer);
    }
    ~MetalFrames() { SDL_ReleaseGPUTransferBuffer(device.get(), transfer); }

    void render_backdrop(woe::LevelRenderer& scene, const woe::Viewport& view, woe::CameraPose pose) {
        woe_test::require_sdl(world.resize(view.width(), view.height()));
        scene.initialize_gpu(device.get());
        scene.render_gpu(world.colorTarget(), pose);
    }

    void draw_overlay(const woe::Helmet& helmet) {
        woe_test::require_sdl(helmet.compose(overlay, world.colorTarget(), screen.colorTarget()));
    }

    void compare_overlay(const woe::Helmet& helmet, const std::vector<std::uint32_t>& expected) {
        draw_overlay(helmet);
        compare(screen.colorTarget(), helmet.width(), helmet.height(), expected);
    }

    void compare(SDL_GPUTexture* target, int width, int height, const std::vector<std::uint32_t>& expected) {
        using woe_test::require_sdl;
        const auto count = woe_test::frame_pixel_count(width, height);
        if (!target || count > capacity || expected.size() != count)
            throw std::invalid_argument("Invalid Metal comparison dimensions");

        SDL_GPUTextureRegion source{};
        source.texture = target;
        source.w = Uint32(width);
        source.h = Uint32(height);
        source.d = 1;
        SDL_GPUTextureTransferInfo destination{};
        destination.transfer_buffer = transfer;
        auto* commands = SDL_AcquireGPUCommandBuffer(device.get());
        require_sdl(commands);
        if (!vortex::gpu::recordCopyPass(commands, [&](SDL_GPUCopyPass* copy) {
                SDL_DownloadFromGPUTexture(copy, &source, &destination);
            })) {
            const std::runtime_error error(SDL_GetError());
            SDL_CancelGPUCommandBuffer(commands);
            throw error;
        }
        require_sdl(SDL_SubmitGPUCommandBuffer(commands));
        require_sdl(SDL_WaitForGPUIdle(device.get()));
        const auto* rgba =
            static_cast<const std::uint8_t*>(SDL_MapGPUTransferBuffer(device.get(), transfer, false));
        require_sdl(rgba);
        bool equal = true;
        for (auto pixel : expected) {
            for (int shift : {24, 16, 8, 0})
                equal &= *rgba++ == std::uint8_t(pixel >> shift);
        }
        SDL_UnmapGPUTransferBuffer(device.get(), transfer);
        if (!equal) throw std::runtime_error("CPU/Metal pixel mismatch");
    }
};
