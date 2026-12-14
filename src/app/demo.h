#pragma once

#include "player/player_motion.h"
#include "resources/combat_lighting.h"
#include "resources/game_random.h"
#include "resources/normal_palette.h"
#include "resources/sound.h"
#include "resources/sprites.h"

#include <SDL3/SDL_scancode.h>
#include <vortex/core/frame_sequence.h>
#include <vortex/core/rational_time.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace woe {
class PlaySimulation;
class RscArchive;
struct HudResources;

// 00.DAT supplies a different IRQ count for each recorded input sample.
// The host creates a new level 002 session using the two GameRandom seeds.
class Demo {
public:
    explicit Demo(RscArchive&);
    explicit Demo(std::vector<std::uint8_t> recording);

    // Advance against monotonic active time. False ends this demo session.
    bool advance(PlaySimulation&, std::uint64_t nowNs);
    void suspend() { running_ = false; }
    std::uint32_t duration_ticks() const { return duration_; }
    std::size_t frames_played() const { return (cursor_ - header) / stride; }

private:
    static constexpr std::size_t header = 8, stride = 6;
    std::vector<std::uint8_t> bytes_;
    std::size_t cursor_ = header;
    std::uint32_t duration_{};
    MotionClock clock_;
    bool running_{}, finished_{};

    void dispatch(PlaySimulation&);
};

// 0D81h–1424h, the illustrated field guide after demo play. Borrows menu
// resources. The host supplies active PIT ticks and presents image() at will.
class DemoGuide {
public:
    DemoGuide(RscArchive&, const HudResources&, const std::filesystem::path& executable,
              const CombatLighting* lighting = nullptr, const GameRandom* random = nullptr);
    SoundSink onSound;
    void key(SDL_Scancode code);
    bool tick();
    const std::vector<std::uint32_t>& image();
    unsigned page() const { return page_; }

private:
    struct Entry {
        unsigned base{}, frames{};
        bool rotates{};
        std::vector<std::uint8_t> text;
    };
    enum class Phase { fadeIn, show, erase, fadeOut, done };

    const HudResources& resources_;
    std::array<Entry,16> entries_{};
    std::vector<Sprite> sprites_;
    std::array<Rgb,256> colors_;
    std::vector<std::uint8_t> indices_;
    std::vector<std::uint32_t> pixels_;
    CombatLighting lighting_;
    GameRandom random_;
    vortex::FractionalFrames retraces_;
    Phase phase_ = Phase::fadeIn;
    SDL_Scancode key_ = SDL_SCANCODE_UNKNOWN;
    unsigned page_{}, next_{}, light_{}, scan_{}, frame_{}, angle_{}, turns_{}, age_{}, ticks_{};
    std::size_t cursor_{}, visible_{};
    int x_ = 47, y_ = 142;
    bool dirty_ = true;

    void character();
    void portrait();
    void restart_text();
};
}
