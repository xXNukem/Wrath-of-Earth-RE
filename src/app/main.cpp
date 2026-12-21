#include "app/author_intro.h"
#include "app/campaign.h"
#include "app/campaign_replay.h"
#include "app/demo.h"
#include "app/diagnostics.h"
#include "app/game_audio.h"
#include "app/launch.h"
#include "app/menu.h"
#include "app/original_files.h"
#include "app/play_level.h"
#include "app/preferences.h"
#include "app/save_slot.h"
#include "app/video.h"
#include "app/video_profile.h"
#include "geometry/viewport.h"
#include "localization/catalog.h"
#include "render/lighting/scene.h"
#include "resources/music.h"
#include "resources/rsc_archive.h"
#include "resources/sound.h"
#include "resources/sound_bank.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <vortex/platform/sdl_presentation.h>

#include <cstddef>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
[[noreturn]] void fail(const char* operation) {
    throw std::runtime_error(std::string(operation) + " - " + SDL_GetError());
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
        simulation.prepare_item_readouts(level.scene.use_targets(simulation.camera_active()));
    }
    auto& hud = level.hud ? level.hud->state : still;
    hud.contact = level.scene.hud_contact();
    hud.shades = &level.assets.shade_tables;
    hud.weaponGain = level.scene.weapon_gain();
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

int run(woe::LaunchOptions options, woe::Preferences& prefs, const std::filesystem::path& directory,
        const std::filesystem::path& original,const vortex::world::TrialSession* trial=nullptr) {
    using namespace woe;
    const auto executable = original / "WOE.EXE";
    RscArchive archive(original / "WOE.RSC");
#ifdef VORTEX_HAS_FM
    if (options.audition) {
        GameAudio audio({});
        audio.load_music(archive, executable, *options.audition);
        std::string error;
        if (!audio.open(error)) throw std::runtime_error(error);
        SDL_Log("Music selector %u. Press Ctrl+C to exit.", *options.audition);
        SDL_Event event;
        while (SDL_WaitEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) return 0;
        }
        fail("Music audition");
    }
#endif
    const auto warnFallback = [&] {
        notify_error(prefs.language == Language::spanish
            ? "No se pudo iniciar el renderizado por GPU. Se usará la CPU. Consulta diagnostics.log."
            : "GPU rendering could not start. The game will use the CPU. See diagnostics.log.");
    };
    const bool requestedGpu = prefs.gpu;
    Video video(options,prefs);
    if (!options.direct && requestedGpu && !video.gpu()) warnFallback();
    std::optional<Helmet> helmet;
    if (!options.worldOnly) helmet.emplace(original,video.view());
    using vortex::input::SDLInput;
    SDLInput input(video.window(),{SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D,
                   SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LALT,SDL_SCANCODE_RALT,
                   SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT,
                   SDL_SCANCODE_ESCAPE,SDL_SCANCODE_SPACE},0);
    std::optional<GameAudio> audio;
    if (!options.direct && !author_intro(video.renderer(),input,archive,video.width(),video.height())) return 0;
    MusicSink music;
    SoundSink sounds;
    if (!options.singleFrame) {
        audio.emplace(options.effects ? SoundBank::load(archive, executable)
                                      : SoundBank{});
#ifdef VORTEX_HAS_FM
        if (options.music) {
            try {
                audio->load_music(archive, executable);
                music = [&](MusicCue cue, unsigned levelNumber) {
                    audio->music(cue,levelNumber);
                    if (cue == MusicCue::volume) prefs.music = (prefs.music+1)%11;
                };
            } catch (const std::exception& e) {
                SDL_Log("Music unavailable: %s", e.what());
            }
        }
#endif
        std::string error;
        if (audio->open(error)) {
            sounds = [&audio](Sound sound) { audio->play(sound); };
            if (!options.direct) audio->volume(prefs.effects,prefs.music);
        } else {
            SDL_Log("Audio unavailable: %s", error.c_str());
            music = {};
            audio.reset();
        }
    }
    std::optional<Menu> menu;
    if (!options.direct) {
        menu.emplace(video, input, archive, *helmet, prefs, audio ? &*audio : nullptr, directory, executable);
        if ((prefs.intro || options.forceIntro) && !menu->opening(false)) return 0;
    }
    std::ofstream metrics;
    if (options.profileVideo) {
        metrics.open(directory/"performance.csv",std::ios::app);
        if (!metrics) throw std::runtime_error("Cannot open performance.csv");
        if (metrics.tellp()==0) metrics << "endNS,api,scene,threads,panel,ticks,x,y,heading,viewX,viewY,viewHeading,"
                   "frameMs,inputSimMs,flushMs,prepareMs,renderMs,targetsMs,hudMs,presentPathMs,swapMs\n";
    }
    bool panel=false;
    auto& poses = options.poses;
    std::unique_ptr<Campaign> game;
    std::optional<Demo> demo;
    auto action = menu ? menu->show(nullptr) : MenuAction::start;
    while (true) {
        if (action == MenuAction::quit) return 0;
        if (action == MenuAction::title) {
            if (music && game && !game->level.simulation.game_result()) music(MusicCue::title,0);
            if (demo && !menu->guide(game->session)) return 0;
            game.reset();
            demo.reset();
            action = menu->show(nullptr);
            continue;
        }
        if (action == MenuAction::save) {
            try {
                auto& slot = game->journal;
                slot.name = menu->name;
                slot.level = game->level.assets.level.number();
                slot.write(menu->slot);
                action = MenuAction::resume;
            } catch (const std::exception& e) {
                SDL_Log("Save: %s",e.what());
                menu->message("SAVE FAILED");
                action = menu->show(&game->level);
                continue;
            }
        }
        if (action != MenuAction::resume) {
            const bool loading = action == MenuAction::load;
            const bool attract = action == MenuAction::demo;
            if (menu && !loading && !attract) {
                if (game && music) music(MusicCue::title,0);
                if (!menu->opening(true)) return 0;
            }
            try {
                auto slot = loading ? SaveSlot::read(menu->slot) : SaveSlot{};
                const unsigned difficulty = loading ? slot.difficulty : attract ? 1 : prefs.difficulty;
                const auto start = poses.empty() ? std::optional<CameraPose>{} : poses.front();
                const int viewScale=video.view().tables ? 1 : video.view().scale;
                auto next = std::make_unique<Campaign>(original,difficulty,attract ? 2 : options.startLevel,
                    start,options.threads,viewScale,helmet ? &*helmet : nullptr,trial?&trial->input:nullptr);
                next->level.assets.lightingProfile = options.lightingProfile;
                next->level.set_dynamic_lighting(prefs.dynamicLighting);
                if (options.lightingProbe && prefs.dynamicLighting) {
                    vdl::Diagnostics probe;
                    probe.ambient = probe.sky = probe.fixtures = probe.combat = false;
                    probe.testSource = true;
                    next->level.scene.inspect_lighting(probe);
                }
                auto& simulation = next->level.simulation;
                if (!loading) simulation.attach_audio(sounds,music);
                if (helmet && (!options.singleFrame || options.briefingPage))
                    next->begin_hud(*helmet,options.mode,loading ? slot.female : !attract && prefs.female);
                if (loading && !next->restore(std::move(slot),[&](unsigned percent) {
                        return menu->loading(percent);
                    })) {
                    action = menu->show(game ? &game->level : nullptr);
                    continue;
                }
                const bool gpuSelected = prefs.gpu;
                video.start(next->level,prefs,options.reference_video());
                if (trial && options.gpu && !video.gpu())
                    throw VideoError("Requested GPU scene is unavailable");
                if (!options.direct && gpuSelected && !video.gpu()) warnFallback();
                if (attract) demo.emplace(archive);
                if (loading) simulation.attach_audio(sounds,music);
                if (helmet) helmet->reset();
                game = std::move(next);
                if (menu && !attract) simulation.record(game->journal,SDL_GetTicksNS());
                prepare_replay(options.replay,game->session,simulation,game->level.assets.level,SDL_GetTicksNS());
            } catch (const std::exception& e) {
                if (!loading) throw;
                SDL_Log("Load: %s",e.what());
                menu->message("CANNOT LOAD GAME");
                action = menu->show(game ? &game->level : nullptr);
                continue;
            }
        }
        if (menu) input.invalidateContext();
        VideoProfile profile(options.profileVideo ? &metrics : nullptr);
        profile.visible=panel && !demo;
        const auto& view=video.view();
        const bool gpu=video.gpu();
#ifdef SDL_PLATFORM_WINDOWS
        bool reportedFrame = false;
#endif
        auto& output=video.output();
        auto& session = game->session;
        auto& level = game->level;
        std::size_t waypoint=0;
        auto previousShading = options.shading;
        if (options.briefingPage) seek_briefing(*level.hud, options.briefingPage);
        HudReadouts still;
        still.player=&session.player;
        still.weapons=&session.weapons;
        still.sonar=&level.simulation.sonar;
        still.mode=options.mode;
        still.cursor=HudPoint{160,120};
        bool announced=false;
        while (true) {
            if (trial) {
                bool suspended=false;
                if (!trial->running([&]{
                    suspended=true;
                    SDL_PumpEvents();
                    SDL_Delay(12);
                })) return 0;
                if (suspended) level.simulation.reset(SDL_GetTicksNS());
            }
            profile.begin(level.simulation.elapsed_ticks());
            if (!options.singleFrame) {
                auto& simulation = level.simulation;
                simulation.set_use_targets(level.scene.use_targets());
                const auto motionScale=video.motion_scale();
                InputResult result = InputResult::ready;
                if (demo) {
                    const auto status = vortex::input::pollWindow(input.windowId(),[&](SDL_Event& e) {
                        input.handleEvent(e,false);
                        return e.type != SDL_EVENT_KEY_DOWN && e.type != SDL_EVENT_MOUSE_BUTTON_DOWN;
                    });
                    if (status == vortex::input::PumpStatus::quit) return 0;
                    if (!input.focused()) demo->suspend();
                    if (status == vortex::input::PumpStatus::stopped ||
                        (input.focused() && !demo->advance(simulation,SDL_GetTicksNS()))) {
                        action = MenuAction::title;
                        break;
                    }
                } else {
                    const float speed = float(prefs.sensitivity)/10.f;
                    result = update_play_input(input,simulation,poses.size()>1,motionScale.x,
                                               motionScale.y,menu ? &prefs.active() : nullptr,speed,menu ? &profile.visible : nullptr);
                    panel=profile.visible;
                }
                if (result == InputResult::menu || result == InputResult::pause) {
                    if (!menu) return 0;
                    action = menu->show(&game->level);
                    break;
                }
                if (result == InputResult::quit) return 0;
                if (result == InputResult::capture_failed) fail("Mouse capture");
                if (audio) audio->pause(!input.focused());
                if (simulation.ready_to_load()) {
                    poses.clear();
                    level.change_level(*level.assets.level.requested_level(),helmet ? &*helmet : nullptr);
                } else if (result == InputResult::next_pose) {
                    waypoint = (waypoint + 1) % poses.size();
                    simulation.relocate(poses[waypoint], SDL_GetTicksNS());
                }
            }
            if (menu && video.resized()) {
                try {
                    video.apply(prefs, input, *helmet, &level);
                } catch (const std::exception& e) {
                    notify_error(localization::ui(prefs.language, "DISPLAY ERROR") + "\n" + e.what(), video.window());
                }
            }
            bool paletteChanged=level.assets.apply_palette(*session.lighting,session.player.display_flash());
            if (level.hud && helmet->set_contrast(level.hud->state,level.assets.palette,level.assets.planes.colors))
                paletteChanged=true;
            const auto pose = level.simulation.pose();
            const auto camera = menu && !demo && prefs.modern && view.tables
                ? level.simulation.visual_pose() : pose;
            const auto shading = session.player.infrared_active() && options.shading != Shading::unshaded
                ? Shading::infrared : options.shading;
            const bool freeze = !paletteChanged && shading == previousShading &&
                                (level.simulation.modal() || level.simulation.game_result());
            profile.before_world();
            const auto request=vortex::OverlayRequest::worldOnly(view.width(),view.height(),freeze);
#ifdef WOE_GPU
            auto* target=gpu ? output.beginGpu() : nullptr;
            if (gpu && !target) fail("GPU synchronization");
            auto* worldTarget=helmet ? video.world() : target;
#endif
            profile.after_sync();
            if (!level.frame.draw(request,[&](auto& pixels) {
                const auto ticks=level.simulation.item_animation_ticks();
#ifdef WOE_GPU
                if (gpu) {
                    level.scene.render_gpu(worldTarget, camera, shading, nullptr, ticks, profile.timing(), pose);
                    return true;
                }
#endif
                level.scene.render_into(pixels, camera, shading, ticks, profile.timing(), pose);
                return true;
            })) fail("World view");
            profile.before_hud();
            previousShading = shading;
            level.simulation.prepare_shortcuts(menu && !demo ? &prefs.active() : nullptr);
            const bool drewUseHand = helmet && update_hud(*helmet, level, still, pose, options.singleFrame);
            if (level.hud && audio && prefs.subtitles)
                helmet->subtitle(audio->current_voice(),level.assets.level,level.hud->page,level.hud->state);
            const auto* page=view.tables && helmet ? helmet->full_page() : nullptr;
            if (page) {
                profile.before_present();
                if (!video.page(*page)) fail("Full-screen page");
            } else {
                const auto* upload=&level.frame.world();
#ifdef WOE_GPU
                if (gpu) {
                    if (helmet && !helmet->compose(video.overlay(),worldTarget,target)) fail("GPU helmet");
                    upload=nullptr;
                }
#endif
                if (!gpu && helmet) upload = &helmet->compose(*upload);
                profile.before_present();
                if (profile.active() && !options.capture) {
                    if (!vortex::presentation::presentFrame(video.renderer(),[&] {
                        return output.queue(upload) && (!profile.visible || profile.draw(video));
                    },std::nullopt,[&](bool,Uint64 ns) { profile.presented(ns); })) fail("Profile presentation");
                } else if (!output.present(upload, options.capture,std::nullopt)) fail("Frame presentation");
#ifdef SDL_PLATFORM_WINDOWS
                if (!reportedFrame && !level.frame.retainedBase()) {
                    SDL_Log("Video frame scene=%s present=ok internal=%dx%d",
                            gpu ? "GPU" : "CPU", video.width(), video.height());
                    reportedFrame = true;
                }
#endif
            }
#ifdef SDL_PLATFORM_WINDOWS
            if (options.diagnoseGpu) {
                if (!reportedFrame) throw VideoError("GPU diagnostic did not render a world frame");
                return video.verify_gpu_frame() ? 0 : 2;
            }
#endif
            if (trial && !announced) {
                if (trial->capture) SDL_Log("Trial pose x=%u y=%u heading=%u",
                    unsigned(pose.x),unsigned(pose.y),unsigned(pose.heading));
                trial->presented();
                announced=true;
            }
            options.capture = nullptr;
            game->published(level.frame.retainedBase(),drewUseHand);
            if (menu && !demo) game->journal.append({SessionEvent::Kind::frame,0,int(level.frame.retainedBase()),int(drewUseHand)});
            if (profile.timing()) profile.finish(video,level.scene.threads(),level.simulation.elapsed_ticks(),pose,camera);
            const auto result=level.simulation.game_result();
            if (menu && result && !level.simulation.modal()) {
                action = MenuAction::title;
                break;
            }
            if (options.singleFrame || (result && (*result!=2 || !level.hud))) return 0;
        }
    }
}
}

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using namespace woe;
    int result = 1;
    Preferences prefs;
    std::optional<Diagnostics> diagnostics;
    const bool gpuTrial=argc==4 && std::string(argv[3])=="--gpu";
    if ((argc==3 || gpuTrial) && std::string(argv[1])=="--vortex-play") {
        try {
            vortex::world::TrialSession trial(fs::u8path(argv[2]));
            LaunchOptions options;
            options.direct=true;
            options.startLevel=unsigned(trial.input.ordinal);
            prefs.gpu=options.gpu=gpuTrial;
            prefs.automatic=false;
            const auto image=(trial.directory/"frame.bmp").u8string();
            if (trial.capture) { options.singleFrame=true; options.capture=image.c_str(); }
            if (!SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
            result=run(options,prefs,trial.directory,trial.input.resources,&trial);
        } catch (const std::exception& e) { SDL_Log("Play failed: %s",e.what()); }
        SDL_Quit();
        return result;
    }
    try {
        prefs.select(system_language());
        std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("WoE", "WrathOfEarthRE"), SDL_free);
        const std::string pathError = path ? "" : SDL_GetError();
        auto directory = path ? fs::u8path(path.get()) : fs::path{};
#ifdef WOE_DEVELOPMENT_ORIGINAL
        // Isolate automated live sessions, including save slots and diagnostics.
        if (const auto* root = SDL_getenv("WOE_PREF_PATH"); root && *root) {
            directory = fs::absolute(fs::u8path(root));
            fs::create_directories(directory);
        }
#endif
        diagnostics.emplace(directory);
        auto options = parse_arguments(argc, argv);
        if (!options.reference_video()) {
            if (directory.empty()) throw std::runtime_error("SDL_GetPrefPath - " + pathError);
            prefs.load(directory / "settings.cfg");
            if (options.gpu || options.diagnoseGpu) {
                prefs.gpu = options.gpu;
                prefs.automatic = !options.gpu;
            }
            if (options.explicitScale) prefs.scale = options.scale;
        }

        if (options.dynamicLighting) {
            prefs.savedLighting = prefs.dynamicLighting;
            prefs.dynamicLighting = *options.dynamicLighting;
        }
        const auto* base = SDL_GetBasePath();
        if (!base) fail("SDL_GetBasePath");
        fs::path development;
#ifdef WOE_DEVELOPMENT_ORIGINAL
        development = fs::u8path(WOE_DEVELOPMENT_ORIGINAL);
#endif
        const auto files = locate_original(fs::u8path(base), development);
        if (files.missing.empty()) {
            if (options.capture && files.contains(fs::u8path(options.capture)))
                throw std::invalid_argument("Capture would overwrite an original DOS file");
            if (!SDL_Init(SDL_INIT_VIDEO)) throw VideoError(std::string("SDL_Init - ") + SDL_GetError());
            result = run(std::move(options), prefs, directory, files.directory);
        } else {
            notify_error(files.instructions(prefs.language));
        }
    } catch (const VideoError& e) {
        const std::string help = prefs.language == Language::spanish
            ? "No se pudo iniciar el vídeo. Comprueba el controlador gráfico y la instalación de SDL3."
            : "Video initialization failed. Check your graphics driver and SDL3 installation.";
        notify_error(help + "\n\n" + e.what());
    } catch (const std::exception& e) {
        const std::string help = prefs.language == Language::spanish
            ? "El juego no puede continuar. Comprueba los archivos de DOS, las bibliotecas del port y el "
              "controlador gráfico. Consulta diagnostics.log para más detalles."
            : "The game cannot continue. Check the DOS files, bundled libraries and graphics driver. "
              "See diagnostics.log for details.";
        notify_error(help + "\n\n" + e.what());
    } catch (...) {
        notify_error(prefs.language == Language::spanish ? "Error inesperado del juego."
                                                         : "Unexpected game error.");
    }
    diagnostics.reset();
    SDL_Quit();
    return result;
}
