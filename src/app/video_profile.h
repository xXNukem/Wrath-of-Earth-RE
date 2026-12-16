#pragma once

#include "render/level_renderer.h"

#include <cstdint>
#include <array>
#include <iosfwd>

namespace woe {
class Video;

// Main-thread wall times. GPU recording includes driver waits, never GPU timestamps.
class VideoProfile {
public:
    explicit VideoProfile(std::ostream* log) : log_(log) {}
    bool visible{};
    bool active() const { return visible || log_; }
    void begin(std::uint64_t ticks);
    SceneTiming* timing() { return start_ ? &scene_ : nullptr; }
    void before_world();
    void after_sync();
    void before_hud();
    void before_present();
    void presented(std::uint64_t ns) { swapMs_=ns*1e-6; }
    void finish(const Video&, unsigned threads, std::uint64_t ticks, CameraPose pose, CameraPose camera);
    bool draw(const Video&) const;
private:
    std::ostream* log_;
    SceneTiming scene_{}, sum_{};
    std::uint64_t start_{}, world_{}, hud_{}, present_{}, ticks_{};
    double elapsed_{}, total_{}, input_{}, hudMs_{}, presentMs_{};
    std::uint64_t count_{}, frames_{};
    std::uint64_t last_{}, synced_{};
    double swapMs_{};
    std::array<std::array<char,96>,6> lines_{};
};
}
