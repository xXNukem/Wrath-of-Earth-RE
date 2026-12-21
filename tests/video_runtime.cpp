#include "app/diagnostics.h"
#include "app/launch.h"
#include "app/menu.h"
#include "app/play_level.h"
#include "app/preferences.h"
#include "app/video.h"
#include "app/video_profile.h"
#include "play_fixture.h"
#include "resources/rsc_archive.h"
#include "test_check.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace fs = std::filesystem;
using woe_test::require;

void check(bool ok) {
    if (!ok) throw std::runtime_error(SDL_GetError());
}

void viewport(woe::Video& video, double aspect) {
    int w, h;
    SDL_FRect rect{};
    check(SDL_GetRenderOutputSize(video.renderer(), &w, &h));
    check(SDL_GetRenderLogicalPresentationRect(video.renderer(), &rect));
    const auto width = std::min(double(w), h * aspect);
    const auto height = std::min(double(h), w / aspect);
    require(std::abs(rect.w - width) <= 1 && std::abs(rect.h - height) <= 1 &&
            std::abs(rect.x * 2 + rect.w - w) <= 1 && std::abs(rect.y * 2 + rect.h - h) <= 1,
            "Incorrect presentation rectangle");
}

void profile_panel(woe::Video& video) {
    woe::VideoProfile profile(nullptr);
    profile.begin(0);
    require(!profile.timing(),"Profile active by default");
    profile.visible=true;
    profile.begin(0);
    profile.before_world();
    profile.after_sync();
    profile.before_hud();
    profile.before_present();
    SDL_Delay(510); // Let the half-second sampling window close.
    profile.finish(video,2,128,{},{});
    auto* renderer=video.renderer();
    SDL_FRect rect{},after{};
    check(SDL_GetRenderLogicalPresentationRect(renderer,&rect));
    check(SDL_SetRenderDrawColor(renderer,0,0,0,255) && SDL_RenderClear(renderer) && profile.draw(video));
    check(SDL_GetRenderLogicalPresentationRect(renderer,&after));
    require(rect.x==after.x && rect.y==after.y && rect.w==after.w && rect.h==after.h,"Panel changed viewport");
    const auto frame=vortex::presentation::readFrame(renderer,SDL_PIXELFORMAT_RGBA32,nullptr);
    check(bool(frame));
    // Readback leaves a drawable acquired. Finish the diagnostic frame before
    // the resize tests change its extent, even on a CPU scene with Metal output.
    check(SDL_RenderPresent(renderer));
    // At the initial 640x480 output each line has its own nine-pixel band.
    if (frame->w==640 && frame->h==480) {
        for (int line=0;line<6;++line) {
            int ink=0;
            for (int y=9+9*line;y<17+9*line;++y) {
                const auto* row=static_cast<const Uint8*>(frame->pixels)+y*frame->pitch;
                for (int x=9;x<404;++x) if (row[x*4+1]>180) ++ink;
            }
            require(ink>20,"Empty diagnostic line");
        }
    }
}

void draw(woe::Video& video, woe::PlayLevel& level, woe::Helmet& helmet) {
    require(video.width() == helmet.width() && video.height() == helmet.height(), "Stale HUD size");
#ifdef WOE_GPU
    if (video.gpu()) {
        auto* target = video.output().beginGpu();
        check(target != nullptr);
        level.scene.render_gpu(video.world());
        check(helmet.compose(video.overlay(), video.world(), target));
        check(video.output().present(nullptr));
        return;
    }
#endif
    const auto world = level.scene.render();
    check(video.output().present(&helmet.compose(world.pixels)));
}

void send_menu_keys(woe::Menu& menu, woe::PlayLevel& level, woe::Video& video,
                    const std::vector<SDL_Scancode>& keys, bool clickLighting=false) {
    if (SDL_GetKeyboardFocus() != video.window()) {
        check(SDL_RaiseWindow(video.window()) && SDL_SyncWindow(video.window()));
        SDL_PumpEvents();
    }
    require(SDL_GetKeyboardFocus() == video.window(), "Menu test needs keyboard focus");
    SDL_FlushEvent(SDL_EVENT_MOUSE_MOTION);
    for (const auto key : keys) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.windowID = SDL_GetWindowID(video.window());
        event.key.scancode = key;
        check(SDL_PushEvent(&event));
    }
    if (clickLighting) {
        int w,h;
        check(SDL_GetWindowSize(video.window(),&w,&h));
        const auto bounds=woe::menu_bounds(woe::MenuPage::list,9);
        SDL_Event click{};
        click.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        click.button.windowID=SDL_GetWindowID(video.window());
        click.button.button=SDL_BUTTON_LEFT;
        click.button.x=float(w)/2;
        click.button.y=float((bounds.y+7*22+11)*h)/240;
        check(SDL_PushEvent(&click));
    }
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;
    check(SDL_PushEvent(&quit));
    require(menu.show(&level) == woe::MenuAction::quit, "Menu exit");
}

void exercise_menu(woe::Menu& menu, woe::PlayLevel& level, woe::Video& video, const fs::path& prefs) {
    // Adjust FOV twice without navigating again, then toggle Helmet Frame and
    // quit directly in the submenu. Closing Game Options must not be required.
    send_menu_keys(menu, level, video, {SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN, SDL_SCANCODE_DOWN,
        SDL_SCANCODE_RETURN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN,
        SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT, SDL_SCANCODE_UP},true);
    level.scene.render();
    require(level.scene.lighting_scene()!=nullptr,"Lighting menu did not affect the live level");
    woe::Preferences saved;
    require(saved.load(prefs / "settings.cfg") && saved.fov == 65 && !saved.helmetFrame && saved.dynamicLighting &&
            video.view().tables && !video.view().helmetFrame, "Deferred video change or lost menu row");
}

void exercise(const fs::path& data, const fs::path& prefs, bool native) {
    woe::Preferences settings;
    settings.vsync = false;
    settings.gpu = !native; // Force a failed GPU request with the dummy driver.
    woe::Video video({}, settings);
    require(!video.gpu() && !settings.gpu, "GPU reported after fallback");
    vortex::input::SDLInput input(video.window(), {}, 0);
    woe::Helmet helmet(data, video.view());
    woe::PlaySession session(data);
    woe::PlayLevel level(data, 0, {}, 2, 1, session, helmet.shared_bank());
    auto& hud = woe_test::attach_hud(level, session, helmet.resources());
    hud.select(woe::HudMode::automap);
    const auto pose = level.simulation.pose();
    video.start(level, settings, false);
    profile_panel(video);
    const auto apply = [&] {
        video.apply(settings, input, helmet, &level);
        require(input.windowId() == SDL_GetWindowID(video.window()), "Input still targets old window");
        const auto now = level.simulation.pose();
        require(now.x == pose.x && now.y == pose.y && now.heading == pose.heading &&
                hud.state.mode == woe::HudMode::automap, "Session or HUD changed");
    };
    woe::RscArchive archive(data / "WOE.RSC");
    woe::Menu menu(video, input, archive, helmet, settings, nullptr, prefs, data / "WOE.EXE");
    if (!native) exercise_menu(menu, level, video, prefs);
#if defined(SDL_PLATFORM_WINDOWS) && defined(WOE_GPU)
    if (native) {
        // Select GPU from CPU in the actual Video Options menu with a live level.
        send_menu_keys(menu, level, video, {SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN, SDL_SCANCODE_DOWN,
            SDL_SCANCODE_RETURN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT});
        woe::Preferences saved;
        require(saved.load(prefs / "settings.cfg") && saved.gpu && !saved.automatic &&
                settings.gpu && video.gpu(), "Menu did not activate GPU");
        draw(video, level, helmet);
        require(video.verify_gpu_frame(), "GPU menu frame failed");
        profile_panel(video);
    } else {
        require(!video.verify_gpu_frame(), "CPU scene passed the GPU check");
    }
#endif
    settings.dynamicLighting = true;
    settings.fov = 0;
    settings.helmetFrame = true;
    settings.aspect = 3;
    apply();
    for (bool gpu : {false, true}) {
        if (gpu && !native) break;
        settings.gpu = gpu;
        apply();
        require(video.gpu() == gpu, "Scene backend mismatch");
        for (const auto size : {vortex::DisplayExtent{1050, 450}, {800, 500}, {853, 480}}) {
            check(SDL_SetWindowSize(video.window(), size.width, size.height) && SDL_SyncWindow(video.window()));
            SDL_PumpEvents();
            apply();
            viewport(video, double(size.width) / size.height);
            require(std::abs(double(video.width()) / video.height() - double(size.width) / size.height) < .01,
                    "Stale AUTO projection");
            for (const bool frame : {false, true}) {
                settings.helmetFrame = frame;
                apply();
                draw(video, level, helmet);
                viewport(video, double(size.width) / size.height);
            }
        }
        if (native) {
            const auto before = settings;
            settings.fullscreen = true;
            try {
                apply();
            } catch (const std::exception&) {
                require(settings == before && !(SDL_GetWindowFlags(video.window()) & SDL_WINDOW_FULLSCREEN),
                        "Fullscreen rollback lost previous state");
                draw(video, level, helmet);
                throw;
            }
            const auto output = video.display_info().drawable;
            viewport(video, double(output.width) / output.height);
            settings.fullscreen = false;
            apply();
        }
    }
    settings.gpu = false;
    settings.automatic = true;
    if (native) {
        auto* current = video.renderer();
        apply();
        require(video.gpu() && video.renderer() == current, "AUTO rebuilt the active GPU");
        settings.scale = 0;
        apply();
        draw(video, level, helmet);
        require(video.height() > 480, "MAX did not use physical display modes");
    }
    settings.automatic = false;
    apply();
    for (int aspect : {0, 1, 2}) {
        settings.aspect = aspect;
        settings.scale = 1;
        apply();
        check(SDL_SetWindowSize(video.window(), 1000, 500) && SDL_SyncWindow(video.window()));
        SDL_PumpEvents();
        apply();
        const double ratios[] = {4. / 3, 16. / 9, 21. / 9};
        viewport(video, ratios[aspect]);
    }
    auto* texture = video.output().texture();
    apply();
    require(video.output().texture() == texture, "Reallocated unchanged output");
    if (native) {
        settings.vsync = true;
        apply();
        require(video.output().texture() == texture && settings.vsync, "VSync rebuilt frame");
    }
    const auto previous = settings;
    settings.scale = -1;
    woe_test::expect_rejection<std::invalid_argument>(apply, "Invalid scale accepted");
    require(previous == settings && video.output().texture() == texture, "Failed rollback");
#ifdef WOE_GPU
    if (!native) {
        settings.gpu = true;
        woe_test::expect_rejection<std::runtime_error>(apply, "Dummy GPU unexpectedly available");
        require(previous == settings && !video.gpu() && video.output().texture() == texture, "Failed GPU rollback");
    }
#endif
    draw(video, level, helmet);
}

void run(const fs::path& data, const fs::path& prefs, bool native) {
    fs::create_directories(prefs);
    const auto previousSize = fs::exists(prefs / "diagnostics.log") ? fs::file_size(prefs / "diagnostics.log") : 0;
    {
        woe::Diagnostics log(prefs);
        check(SDL_Init(SDL_INIT_VIDEO));
#if defined(SDL_PLATFORM_WINDOWS) && defined(WOE_GPU)
        const auto* forced = SDL_GetHint(SDL_HINT_GPU_DRIVER);
        const std::string requested = forced ? forced : "";
        {
            woe::VideoSettings automatic;
            automatic.automatic = true;
            woe::Video video({}, automatic);
            require(video.gpu() == native && automatic.automatic, "Incorrect automatic backend");
        }
        const auto* after = SDL_GetHint(SDL_HINT_GPU_DRIVER);
        require(requested == (after ? after : ""), "Driver override leaked");
#endif
        exercise(data, prefs, native);
    }
    std::ifstream in(prefs / "diagnostics.log", std::ios::binary);
    in.seekg(static_cast<std::streamoff>(previousSize));
    const std::string log{std::istreambuf_iterator<char>(in), {}};
    for (const auto* field : {"platform=", "requested=", "scene=CPU", "api=", "device=", "internal=",
                              "output=", "viewport=", native ? "scene=GPU" : "CPU fallback"})
        require(log.find(field) != std::string::npos, "Missing diagnostics");
#if defined(SDL_PLATFORM_WINDOWS) && defined(WOE_GPU)
    for (const auto* field : {"VORTEX_ENABLE_GPU=ON", "SDL_GPU compiled drivers=", "Video requested=Auto",
                              native ? "shaders=ready" : "reason=CPU-fallback",
                              native ? "GPU diagnostic result=ok" : "GPU diagnostic result=failed"})
        require(log.find(field) != std::string::npos, "Incomplete Windows GPU diagnostics");
#endif
}
}

int main(int argc, char** argv) try {
    require(argc == 4, "Expected data directory, temporary directory and backend");
    run(fs::u8path(argv[1]), fs::u8path(argv[2]), std::string_view(argv[3]) == "native");
    SDL_Quit();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    SDL_Quit();
    return 1;
}
