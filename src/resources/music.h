#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

namespace woe {
class RscArchive;

// Decode the six scores once. The sink is synchronous and must not throw or
// reenter the sequencer. No archive access or allocation during playback.
class Music {
public:
    using Byte = std::uint8_t;
    using Write = std::function<void(Byte, Byte)>;
    using Levels = std::array<Byte, 12>;
    static constexpr unsigned scores = 6;
    static constexpr unsigned pit_hz = 1193182;
    static constexpr unsigned pit_divisor = 4659;

    static Music load(RscArchive&, const std::filesystem::path& executable, Write);
    Music(const std::vector<Byte>& driver, const Levels&, Write);
    void start(unsigned selector = 0);
    void enter_level(unsigned level);
    void return_to_title();
    void cycle_volume();
    void adjust_volume(unsigned value);
    void interrupt() noexcept;
    // AH=03, also used to compare one driver call at a time with the DOS trace.
    void advance() noexcept;
    unsigned selector() const { return selector_; }
    unsigned volume() const { return volume_; }

private:
    enum class Action : Byte { program, level, release, hold, note };
    struct Command {
        Action action;
        Byte low{}, high{}, duration{};
    };
    struct Line {
        std::vector<Command> commands;
        std::size_t repeat{};
    };
    struct Score {
        Byte tempo{};
        std::array<Line, 7> lines;
    };
    struct Voice {
        std::size_t cursor{};
        Byte remaining{1}, program{}, high{};
    };
    using Patch = std::array<Byte, 11>;
    std::array<Patch, 64> patches_{};
    std::array<Score, scores> scores_{};
    Levels levels_;
    Write write_;
    std::array<Voice, 7> voices_{};
    std::optional<unsigned> level_;
    unsigned selector_{}, phase_{}, divider_{}, volume_{250}, master_{};

    void read_patch(const std::vector<Byte>&, Byte index);
    Line decode(const std::vector<Byte>&, unsigned list, std::optional<Byte>& global);
    static void validate_loop(const Line&);
    void release() noexcept;
    void select(unsigned selector) noexcept;
    void set_volume(unsigned volume) noexcept;
    void program(unsigned channel, Byte index) noexcept;
    void carrier(unsigned channel, unsigned level) noexcept;
    void step(unsigned channel) noexcept;
};
}
