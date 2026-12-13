#include "app/campaign_replay.h"
#include "app/play_level.h"
#include "app/test_poses.h"
#include "geometry/viewport.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <vortex/platform/sdl_presentation.h>
#ifdef WOE_GPU
#include <vortex/gpu/presenter.h>
#endif

#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
int fail(const char* operation) {
    SDL_Log("%s failed: %s", operation, SDL_GetError());
    return 1;
}

struct LaunchOptions {
    bool singleFrame = false;
    bool gpu = false;
    bool worldOnly = false;
    woe::CampaignReplay replay = woe::CampaignReplay::none;
    woe::HudMode mode = woe::HudMode::search;
    woe::Shading shading = woe::Shading::original_static;
    unsigned threads = 0;
    unsigned briefingPage = 0;
    unsigned startLevel = 0;
    int scale = 1;
    std::vector<woe::CameraPose> poses;
    const char* capture = nullptr; // Borrows argv until the first presentation.
};

unsigned pose_level(std::string_view name) {
    if (name == "alien-key") return 10;
    if (name == "drift-008") return 8;
    if (name == "subducator") return 5;
    return 0;
}

LaunchOptions parse_arguments(int argc, char** argv) {
    LaunchOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke-test") options.singleFrame = true;
#ifdef WOE_GPU
        else if (arg == "--gpu") options.gpu = true;
#endif
        else if (arg == "--scale" && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            if (value.size() != 1 || value[0] < '1' || value[0] > '5') {
                throw std::invalid_argument("Expected --scale 1 through 5");
            }
            options.scale = value[0] - '0';
        } else if (arg == "--briefing-page" && i + 1 < argc) {
            const std::string_view page(argv[++i]);
            if (page != "1" && page != "2") throw std::invalid_argument("Expected briefing page 1 or 2");
            options.briefingPage = page[0] - '0';
        } else if (arg == "--replay" && i + 1 < argc) {
            options.replay = woe::campaign_replay(argv[++i]);
        } else if (arg == "--automap") {
            options.mode = woe::HudMode::automap;
        } else if (arg == "--world-only") {
            options.worldOnly = true;
        } else if (arg == "--unshaded") {
            options.shading = woe::Shading::unshaded;
        } else if (arg == "--serial") {
            options.threads = 1;
        } else if (arg == "--pose" && i + 1 < argc) {
            const std::string_view name(argv[++i]);
            options.poses = woe::test_poses(name);
            options.startLevel = pose_level(name);
            if (options.poses.empty() && name != "initial") throw std::invalid_argument("Unknown test pose");
        } else if (arg == "--capture" && i + 1 < argc) {
            options.capture = argv[++i];
        } else {
            throw std::invalid_argument(
                "Usage: WrathOfEarthRE [--replay 000-mentor|000-actor-door|000-cards|002-explosions|"
                "003-exit|003-alt|00B-final|005-impact|005-defeat|005-module|005-weapons|005-salvo|"
                "009-medipack|009-artifact] [--pose initial|rad-out|subducator|alien-key|drift-008|"
                "mine-entrance|79.5,3.5|25.5,19.5|door-vertical|door-lateral|switch|field|controls] "
                "[--scale 1..5] [--serial] [--world-only] [--automap] [--unshaded] [--gpu] "
                "[--smoke-test [--briefing-page 1|2]] [--capture file.bmp]");
        }
    }
    if (options.briefingPage && (!options.singleFrame || options.worldOnly || options.startLevel != 0)) {
        throw std::invalid_argument("--briefing-page requires a HUD smoke test");
    }
    if (options.replay != woe::CampaignReplay::none) {
        if (options.singleFrame || options.worldOnly || !options.poses.empty()) {
            throw std::invalid_argument("--replay requires live HUD play");
        }
        options.startLevel = woe::replay_level(options.replay);
    }
    return options;
}

void seek_briefing(woe::HudSession& hud, unsigned page) {
    // Sample the real initialization program at its first portrait update on each page.
    constexpr unsigned maxTicks = 8192;
    constexpr unsigned secondPageOffset = 25;
    unsigned portraits = 0;
    for (unsigned tick = 0; tick < maxTicks && portraits < page; ++tick) {
        const bool hadPortrait = hud.page.portrait.has_value();
        hud.advance(1);
        if (!hadPortrait && hud.page.portrait) ++portraits;
    }
    if (page == 2) hud.advance(secondPageOffset);
    if (portraits != page) throw std::runtime_error("Missing requested briefing page");
}

// Only a hand actually drawn and presented consumes one of its visible frames.
bool update_hud(woe::Helmet& helmet, woe::PlayLevel& level, woe::HudReadouts& still,
                woe::CameraPose pose, bool singleFrame) {
    auto& simulation = level.simulation;
    if (level.hud) {
        helmet.present(level.hud->page, &level.hud->campaign);
        if (level.hud->page.screen >= 0 || level.hud->campaign.active() || simulation.game_result()) {
            return false;
        }
        simulation.update_sight(level.scene.sight_candidates());
        simulation.prepare_item_readouts(level.scene.use_targets());
    }
    auto& hud = level.hud ? level.hud->state : still;
    hud.contact = level.scene.hud_contact();
    hud.shades = &level.assets.shade_tables;
    hud.rightHandMoves = simulation.movement().right_hand_moves();
    hud.sceneRowOffset = simulation.scene_row_offset();

    // A still capture samples the settled instruments at the unchanged pose.
    constexpr unsigned settledTick = 128;
    const auto direction = level.assets.camera.direction(pose.heading);
    if (singleFrame) {
        for (unsigned tick = 0; tick < settledTick; tick += 4) {
            helmet.update(level.assets.level, pose, direction, 0, tick, hud);
        }
    }
    return helmet.update(level.assets.level, pose, direction, simulation.stride_phase(),
                         singleFrame ? settledTick : simulation.elapsed_ticks(), hud);
}

int run(LaunchOptions options) {
    using namespace woe;
    const bool gpu = options.gpu;
    const Viewport view(options.scale);
    std::optional<Helmet> helmet;
    if (!options.worldOnly) helmet.emplace("original",view);
    const int width=helmet ? helmet->width() : view.width();
    const int height=helmet ? helmet->height() : view.height();
    vortex::presentation::Display display;
    const vortex::presentation::WindowOptions windowOptions{"Wrath of Earth RE",helmet ? 640 : scene_width*3,
        helmet ? 480 : scene_height*3,SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY};
    if (!display.open(windowOptions,[&](SDL_Window* window) {
#ifdef WOE_GPU
        if (gpu) return vortex::gpu::createPresenter(window,SDL_GPU_SHADERFORMAT_MSL |
                    SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL);
#endif
        return SDL_CreateRenderer(window,nullptr);
    })) return fail("Display");
    auto* renderer=display.renderer();
    if (!vortex::presentation::logicalCanvas(renderer,width,height))
        return fail("SDL_SetRenderLogicalPresentation");

    using vortex::presentation::FrameSource;
    vortex::presentation::FrameTarget output;
    if (!output.prepare(renderer,width,height,gpu ? FrameSource::Gpu : FrameSource::Static,std::nullopt))
        return fail("Frame texture");

#ifdef WOE_GPU
    vortex::presentation::FrameTarget world;
    std::unique_ptr<vortex::gpu::OverlayPass> overlay;
    if (gpu && helmet) {
        if (!world.prepare(renderer,view.width(),view.height(),FrameSource::Gpu))
            return fail("GPU world texture");
        overlay=std::make_unique<vortex::gpu::OverlayPass>(vortex::gpu::presenterDevice(renderer));
    }
#endif
    using vortex::input::SDLInput;
    SDLInput input(display.window(),{SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D,
                   SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LALT,SDL_SCANCODE_RALT,
                   SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT,
                   SDL_SCANCODE_ESCAPE,SDL_SCANCODE_SPACE},0);
    PlaySession session("original");
    auto& poses = options.poses;
    const auto start = poses.empty() ? std::optional<CameraPose>{} : poses.front();
    PlayLevel level("original", options.startLevel, start, options.threads, options.scale, session,
                    helmet ? helmet->shared_bank() : nullptr);
#ifdef WOE_GPU
    if (gpu) level.scene.initialize_gpu(vortex::gpu::presenterDevice(renderer));
#endif
    if (helmet && (!options.singleFrame || options.briefingPage)) {
        level.hud.emplace(helmet->resources(),session.random,session.player,level.simulation.sonar,level.assets.archive());
        level.hud->select(options.mode);
        level.simulation.attach_hud(*level.hud);
    }
    prepare_replay(options.replay,session,level.simulation,level.assets.level,SDL_GetTicksNS());
    std::size_t waypoint=0;
    auto previousShading = options.shading;
    if (options.briefingPage) seek_briefing(*level.hud, options.briefingPage);
    HudReadouts still;
    still.player=&session.player;
    still.weapons=&session.weapons;
    still.sonar=&level.simulation.sonar;
    still.mode=options.mode;
    still.cursor=HudPoint{160,120};
    if (!options.singleFrame) vortex::presentation::changeSync(renderer,1);
    while (true) {
        if (!options.singleFrame) {
            auto& simulation = level.simulation;
            simulation.set_use_targets(level.scene.use_targets());
            const auto motionScale=vortex::input::relativeMotionScale(helmet ? renderer : nullptr,width,height,320,240);
            const auto result = update_play_input(input,simulation,poses.size()>1,motionScale.x,motionScale.y);
            if (result == InputResult::quit) return 0;
            if (result == InputResult::capture_failed) return fail("Mouse capture");
            if (simulation.ready_to_load()) {
                poses.clear();
                level.change_level(*level.assets.level.requested_level(),helmet ? &*helmet : nullptr);
            } else if (result == InputResult::next_pose) {
                waypoint = (waypoint + 1) % poses.size();
                simulation.relocate(poses[waypoint], SDL_GetTicksNS());
            }
        }
        bool paletteChanged=level.assets.apply_palette(*session.lighting,session.player.display_flash());
        if (level.hud && helmet->set_contrast(level.hud->state,level.assets.palette,level.assets.planes.colors))
            paletteChanged=true;
        const auto pose = level.simulation.pose();
        const auto shading = session.player.infrared_active() && options.shading != Shading::unshaded
            ? Shading::infrared : options.shading;
        const bool freeze = !paletteChanged && shading == previousShading &&
                            (level.simulation.modal() || level.simulation.game_result());
        const auto request=vortex::OverlayRequest::worldOnly(view.width(),view.height(),freeze);
#ifdef WOE_GPU
        auto* target=gpu ? output.beginGpu() : nullptr;
        if (gpu && !target) return fail("GPU synchronization");
        auto* worldTarget=helmet ? world.gpuTexture() : target;
#endif
        if (!level.frame.draw(request,[&](auto& pixels) {
            const auto ticks=level.simulation.item_animation_ticks();
#ifdef WOE_GPU
            if (gpu) {
                level.scene.render_gpu(worldTarget, pose, shading, nullptr, ticks);
                return true;
            }
#endif
            level.scene.render_into(pixels, pose, shading, ticks);
            return true;
        })) return fail("World view");
        previousShading = shading;
        const bool drewUseHand = helmet && update_hud(*helmet, level, still, pose, options.singleFrame);
        const auto* upload=&level.frame.world();
#ifdef WOE_GPU
        if (gpu) {
            if (helmet && !helmet->compose(*overlay,worldTarget,target)) return fail("GPU helmet");
            upload=nullptr;
        }
#endif
        if (!gpu && helmet) upload = &helmet->compose(*upload);
        if (!output.present(upload, options.capture,std::nullopt)) return fail("Frame presentation");
        options.capture = nullptr;
        if (!level.frame.retainedBase()) level.assets.level.projectiles.presented();
        if (drewUseHand && level.hud) level.hud->presented_use_hand();
        if (level.hud) level.hud->campaign.presented();
        const auto result=level.simulation.game_result();
        if (options.singleFrame || (result && (*result!=2 || !level.hud))) return 0;
    }
}
}

int main(int argc, char** argv) {
    int result = 1;
    try {
        result = SDL_Init(SDL_INIT_VIDEO) ? run(parse_arguments(argc, argv)) : fail("SDL_Init");
    } catch (const std::exception& e) {
        SDL_Log("%s", e.what());
    }
    SDL_Quit();
    return result;
}
