#pragma once

#include "app/campaign_replay.h"
#include "render/frame.h"
#include "render/hud_state.h"
#include "world/camera_pose.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace woe {
struct LaunchOptions {
    bool direct = false, explicitScale = false;
    bool singleFrame = false, forceIntro = false;
    bool profileVideo = false;
    bool diagnoseGpu = false;
    bool lightingProbe = false;
    bool gpu = false;
    std::optional<bool> dynamicLighting;
    std::filesystem::path lightingProfile;
    bool worldOnly = false;
    bool effects = true;
    bool music = true;
    std::optional<unsigned> audition;
    woe::CampaignReplay replay = woe::CampaignReplay::none;
    woe::HudMode mode = woe::HudMode::search;
    woe::Shading shading = woe::Shading::original_static;
    unsigned threads = 0;
    unsigned briefingPage = 0;
    unsigned startLevel = 0;
    int scale = 1;
    std::vector<woe::CameraPose> poses;
    const char* capture = nullptr; // Borrows argv until the first presentation.

    // The Windows GPU check skips the menu but exercises normal video setup and fallback.
    bool reference_video() const { return direct && !diagnoseGpu; }
};

LaunchOptions parse_arguments(int argc, char** argv);
}
