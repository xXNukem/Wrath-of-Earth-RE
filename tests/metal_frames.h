#pragma once
#include "render/helmet.h"
#include <SDL3/SDL_init.h>
#include <vortex/gpu/copy_pass.h>
#include <vortex/gpu/scene_renderer.h>

struct MetalFrames {
    std::unique_ptr<SDL_GPUDevice,decltype(&SDL_DestroyGPUDevice)> device{
        SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL,false,"metal"),SDL_DestroyGPUDevice};
    static void require(bool ok,const char* message) {
        if (!ok) throw std::runtime_error(message);
    }
    using Target=vortex::gpu::SceneRenderer;
    Target world{device.get(),SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    Target screen{device.get(),SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    vortex::gpu::OverlayPass overlay{device.get()};
    SDL_GPUTransferBuffer* transfer{};

    explicit MetalFrames(const woe::Helmet& helmet) {
        require(bool(device),SDL_GetError());
        require(world.resize(woe::scene_width,woe::scene_height) && screen.resize(helmet.width(),helmet.height()),SDL_GetError());
        SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,Uint32(4*helmet.width()*helmet.height())};
        transfer=SDL_CreateGPUTransferBuffer(device.get(),&info);
        require(transfer,SDL_GetError());
    }
    ~MetalFrames() { SDL_ReleaseGPUTransferBuffer(device.get(),transfer); }

    void compare(SDL_GPUTexture* target,int width,int height,const std::vector<std::uint32_t>& expected) {
        SDL_GPUTextureRegion source{};
        source.texture=target;
        source.w=width;
        source.h=height;
        source.d=1;
        SDL_GPUTextureTransferInfo destination{};
        destination.transfer_buffer=transfer;
        auto* commands=SDL_AcquireGPUCommandBuffer(device.get());
        require(commands,SDL_GetError());
        if (!vortex::gpu::recordCopyPass(commands,[&](SDL_GPUCopyPass* copy) {
                SDL_DownloadFromGPUTexture(copy,&source,&destination);
            })) {
            SDL_CancelGPUCommandBuffer(commands);
            throw std::runtime_error(SDL_GetError());
        }
        require(SDL_SubmitGPUCommandBuffer(commands) && SDL_WaitForGPUIdle(device.get()),SDL_GetError());
        const auto* rgba=static_cast<const std::uint8_t*>(SDL_MapGPUTransferBuffer(device.get(),transfer,false));
        require(rgba,SDL_GetError());
        bool equal=true;
        for (auto pixel:expected) {
            for (int shift:{24,16,8,0}) equal &= *rgba++==std::uint8_t(pixel>>shift);
        }
        SDL_UnmapGPUTransferBuffer(device.get(),transfer);
        require(equal,"CPU/Metal pixel mismatch");
    }
};
