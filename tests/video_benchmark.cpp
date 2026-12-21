#include "app/launch.h"
#include "app/play_level.h"
#include "app/test_poses.h"
#include "app/video.h"
#include "play_fixture.h"
#include "test_check.h"
#include "reference_digest.h"

#include <SDL3/SDL.h>
#include <vortex/gpu/presenter.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

#include "video_gpu_time.h"

namespace {
void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

struct Run {
    std::string backend, motion;
    int scale, frames;
    bool fullscreen, vsync, hud, display;
};

woe::CameraPose sample(woe::CameraPose start, const std::string& motion, int frame) {
    if (motion == "turn") start.heading = (start.heading + frame * 8) & 4095;
    if (motion == "move") start.x += int(24576 * std::sin(frame * .04));
    return start;
}

void measure(const std::filesystem::path& directory, const Run& run) {
    const bool gpu = run.backend == "gpu";
    woe::VideoSettings settings;
    settings.dynamicLighting = SDL_GetHintBoolean("WOE_BENCH_VDL", false);
    settings.aspect = 3;
    settings.fov = 100;
    settings.helmetFrame = false;
    settings.scale = run.scale;
    settings.fullscreen = run.fullscreen;
    settings.vsync = run.vsync;
    settings.gpu = gpu;
    woe::LaunchOptions options;
    options.worldOnly = !run.hud;
    woe::Video video(options, settings);
    woe::Helmet helmet(directory, video.view());
    woe::PlaySession session(directory);
    woe::PlayLevel level(directory, 0, {}, run.backend == "serial" ? 1 : 0, 1, session, helmet.shared_bank());
    auto& hud = woe_test::attach_hud(level, session, helmet.resources());
    hud.state.shades = &level.assets.shade_tables;
    video.start(level, settings, true);
    woe_test::require(video.gpu() == gpu && settings.vsync == run.vsync && settings.fullscreen == run.fullscreen,
                      "Unexpected video configuration");
    auto* device = vortex::gpu::presenterDevice(video.renderer());
    const auto start = run.motion == "actors" ? woe::test_poses("rad-out").front() : level.simulation.pose();
    std::vector<std::uint32_t> pixels;
    const std::vector<std::uint32_t>* last=nullptr;
    std::vector<double> samples;
    samples.reserve(run.frames);
    auto drain = [&] {
        check(SDL_FlushRenderer(video.renderer()));
        if (device) check(SDL_WaitForGPUIdle(device));
    };
    double lighting=0, events=0, sync=0, prepare=0, render=0, targets=0, overlay=0, present=0;
    struct Peak {
        int index{};
        double ms{}, events{}, flush{}, overlay{}, present{};
        woe::SceneTiming scene{};
    } peak;
    woe_test::GpuTime engine;
    double gpuStart=0;
    Uint64 begin=0;
    for (int i = -30; i < run.frames; ++i) {
        if (!i) {
            drain();
            gpuStart = engine.milliseconds();
            begin = SDL_GetTicksNS();
        }
        const auto t0 = SDL_GetTicksNS();
        SDL_Event event;
        while (SDL_PollEvent(&event)) if (event.type == SDL_EVENT_QUIT) throw std::runtime_error("Stopped");
        const auto pose = sample(start, run.motion, i);
        const auto t1 = SDL_GetTicksNS();
        auto* target = gpu ? video.output().beginGpu() : nullptr;
        const auto t2 = SDL_GetTicksNS();
        woe::SceneTiming time;
        constexpr auto shade = woe::Shading::original_static;
        if (gpu) {
            check(target != nullptr);
            level.scene.render_gpu(run.hud ? video.world() : target, pose, shade, nullptr, 0, &time);
        } else level.scene.render_into(pixels, pose, shade, 0, &time);
        const auto t3 = SDL_GetTicksNS();
        const auto* upload = gpu ? nullptr : &pixels;
        if (run.hud) {
            helmet.update(level.assets.level, pose, level.assets.camera.direction(pose.heading), 0, i+30, hud.state);
            if (gpu) check(helmet.compose(video.overlay(), video.world(), target));
            else upload = &helmet.compose(pixels);
        }
        last=upload;
        const auto t4 = SDL_GetTicksNS();
        if (run.display) check(video.output().present(upload, nullptr, std::nullopt));
        const auto end = SDL_GetTicksNS();
        if (i < 0) continue;
        samples.push_back((end-t0)*1e-6);
        if (samples.back()>peak.ms)
            peak={i,samples.back(),(t1-t0)*1e-6,(t2-t1)*1e-6,(t4-t3)*1e-6,(end-t4)*1e-6,time};
        events += (t1-t0)*1e-6;
        sync += (t2-t1)*1e-6;
        lighting += time.lightingMs;
        prepare += time.prepareMs;
        render += time.renderMs;
        targets += time.targetsMs;
        overlay += (t4-t3)*1e-6;
        present += (end-t4)*1e-6;
    }
    const auto tail = SDL_GetTicksNS();
    drain();
    const auto end = SDL_GetTicksNS();
    const double gpuEnd = engine.milliseconds();
    const double n = run.frames, mean = (end-begin)*1e-6/n;
    // Read back only after timing and the final drain. Include the HUD when enabled.
    woe_test::Digest digest;
    if (gpu) {
        const auto frame=vortex::presentation::readFrame(video.renderer(),SDL_PIXELFORMAT_RGBA8888,
                                                          video.output().texture());
        check(bool(frame));
        for (int y=0;y<frame->h;++y) {
            const auto* row=static_cast<const Uint8*>(frame->pixels)+y*frame->pitch;
            for (int x=0;x<frame->w;++x) digest.sample(reinterpret_cast<const Uint32*>(row)[x]);
        }
    } else for (auto pixel:*last) digest.sample(pixel);
    std::cerr << "Worst frame " << peak.index << " ms=" << peak.ms << " events=" << peak.events
              << " flush=" << peak.flush << " prepare=" << peak.scene.prepareMs
              << " render=" << peak.scene.renderMs << " targets=" << peak.scene.targetsMs
              << " overlay=" << peak.overlay << " present=" << peak.present << '\n';
    std::sort(samples.begin(),samples.end());
    double variance = 0;
    const auto average = std::accumulate(samples.begin(),samples.end(),0.)/n;
    for (auto ms : samples) variance += (ms-average)*(ms-average);
    int w,h;
    check(SDL_GetRenderOutputSize(video.renderer(),&w,&h));
    std::cout << (gpu ? SDL_GetGPUDeviceDriver(device) : run.backend) << ',' << level.scene.threads()
              << ',' << run.scale << ',' << video.width() << 'x' << video.height() << ',' << w << 'x' << h
              << ',' << run.motion << ',' << run.fullscreen << ',' << settings.vsync << ',' << run.hud
              << ',' << run.display << ',' << n << ',' << 1000/mean << ',' << 1000/samples.back()
              << ',' << mean << ',' << samples[std::size_t(std::ceil(n*.95))-1]
              << ',' << samples[std::size_t(std::ceil(n*.99))-1] << ',' << samples.back()
              << ',' << std::sqrt(variance/n) << ',' << events/n << ',' << sync/n << ',' << prepare/n
              << ',' << render/n << ',' << targets/n << ',' << overlay/n << ',' << present/n
              << ',' << (end-tail)*1e-6 << ','
              << (gpuStart>=0 && gpuEnd>gpuStart ? (gpuEnd-gpuStart)/n : -1) << ',' << digest.value << std::endl;
    std::cerr << "VDL=" << settings.dynamicLighting << " lightingMs=" << lighting/n << '\n';
}
}

int main(int argc, char** argv) try {
    const bool legacy = argc == 2 || (argc == 3 && std::string(argv[2]) == "--no-present");
    woe_test::require(legacy || argc == 10,
        "video_benchmark original [--no-present | cpu|serial|gpu scale static|turn|move|actors fullscreen vsync hud present frames]");
    check(SDL_Init(SDL_INIT_VIDEO));
    std::cout << "api,threads,scale,internal,output,scene,fullscreen,vsync,hud,present,n,fps,minFps,ms,p95,p99,max,sd,events,flush,prepare,render,targets,overlay,presentation,drainBatch,wddm3D,lastRGBA\n";
    const auto dir = std::filesystem::u8path(argv[1]);
    if (legacy) {
        for (int scale : {2,4,6})
            for (auto backend : {"cpu","gpu"})
                measure(dir,{backend,"static",scale,300,false,false,true,argc==2});
    } else {
        Run run{argv[2],argv[4],std::stoi(argv[3]),std::stoi(argv[9]),bool(std::stoi(argv[5])),
                bool(std::stoi(argv[6])),bool(std::stoi(argv[7])),bool(std::stoi(argv[8]))};
        woe_test::require(run.frames>0 && (run.backend=="cpu" || run.backend=="gpu" || run.backend=="serial") &&
            (run.motion=="static" || run.motion=="turn" || run.motion=="move" || run.motion=="actors"),"Invalid run");
        measure(dir,run);
    }
    SDL_Quit();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    SDL_Quit();
    return 1;
}
