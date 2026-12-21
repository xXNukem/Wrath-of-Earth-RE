#include "app/launch.h"
#include "app/test_poses.h"

#include <filesystem>
#include <stdexcept>
#include <string_view>

namespace woe {
namespace {
unsigned pose_level(std::string_view name) {
    if (name == "alien-key") return 10;
    if (name == "drift-008") return 8;
    if (name == "subducator") return 5;
    return 0;
}

}

LaunchOptions parse_arguments(int argc, char** argv) {
    LaunchOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke-test") options.singleFrame = true;
        else if (arg == "--profile-video") options.profileVideo = true;
        else if (arg == "--intro") options.forceIntro = true;
        else if (arg == "--no-music") options.music = false;
        else if (arg == "--no-effects") options.effects = false;
#ifdef VORTEX_HAS_FM
        else if (arg == "--music-only" && i + 1 < argc) {
            const std::string_view track(argv[++i]);
            if (track.size() != 1 || track.front() < '0' || track.front() > '5')
                throw std::invalid_argument("Expected music selector 0 through 5");
            options.audition = unsigned(track.front() - '0');
        }
#endif
        else if (arg == "--lighting" && i + 1 < argc) {
            const std::string_view mode(argv[++i]);
            if (mode != "original" && mode != "vortex")
                throw std::invalid_argument("Expected --lighting original or vortex");
            options.dynamicLighting = mode == "vortex";
        }
        else if (arg == "--lighting-profile" && i + 1 < argc) {
            if (!options.lightingProfile.empty() || !argv[i + 1][0] ||
                std::string_view(argv[i + 1]).substr(0, 2) == "--")
                throw std::invalid_argument("Expected one lighting profile path");
            options.lightingProfile = std::filesystem::u8path(argv[++i]);
        }
        else if (arg == "--gpu") options.gpu = true;
#ifdef _WIN32
        else if (arg == "--diagnose-gpu") {
            options.diagnoseGpu = true;
            options.singleFrame = true;
        }
#endif
        else if (arg == "--scale" && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            if (value.size() != 1 || value[0] < '1' || value[0] > '5') {
                throw std::invalid_argument("Expected --scale 1 through 5");
            }
            options.explicitScale = true;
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
            options.direct = true;
            options.lightingProbe = name == "vdl-probe";
            options.poses = woe::test_poses(name);
            options.startLevel = pose_level(name);
            if (options.poses.empty() && name != "initial") throw std::invalid_argument("Unknown test pose");
        } else if (arg == "--capture" && i + 1 < argc) {
            options.capture = argv[++i];
        } else {
            throw std::invalid_argument(
                "Usage: WrathOfEarthRE [--replay 000-mentor|000-actor-door|000-cards|002-explosions|"
                "003-exit|003-alt|00B-final|005-impact|005-defeat|005-module|005-weapons|005-salvo|"
                "009-medipack|009-artifact] [--pose initial|blackout|vdl-author|rad-out|subducator|alien-key|drift-008|"
                "mine-entrance|79.5,3.5|25.5,19.5|door-vertical|door-lateral|switch|field|controls] "
                "[--scale 1..5] [--serial] [--world-only] [--automap] [--unshaded] [--gpu] "
                "[--lighting original|vortex] [--lighting-profile file.vlight] [--profile-video] "
                "[--intro] [--no-music] [--no-effects] "
#ifdef _WIN32
                "[--diagnose-gpu] "
#endif
#ifdef VORTEX_HAS_FM
                "[--music-only 0..5] "
#endif
                "[--smoke-test [--briefing-page 1|2]] [--capture file.bmp]");
        }
    }
    if (options.diagnoseGpu && argc != (options.gpu ? 3 : 2) + (options.dynamicLighting ? 2 : 0))
        throw std::invalid_argument("Usage: WrathOfEarthRE --diagnose-gpu [--gpu]");
    if (options.audition && (!options.music || options.singleFrame))
        throw std::invalid_argument("Music audition requires real-time music playback");
    if (options.briefingPage && (!options.singleFrame || options.worldOnly || options.startLevel != 0)) {
        throw std::invalid_argument("--briefing-page requires a HUD smoke test");
    }
    if (options.replay != woe::CampaignReplay::none) {
        if (options.singleFrame || options.worldOnly || !options.poses.empty()) {
            throw std::invalid_argument("--replay requires live HUD play");
        }
        options.startLevel = woe::replay_level(options.replay);
    }
    options.direct = options.direct || options.singleFrame || options.worldOnly || options.capture ||
                     options.audition || options.replay != CampaignReplay::none ||
                     options.mode != HudMode::search || options.shading != Shading::original_static;
    return options;
}

}
