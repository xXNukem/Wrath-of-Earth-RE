#pragma once

#include <cstdint>
#include <functional>

namespace woe {
constexpr std::uint16_t sound_key(char first, char second) {
    return std::uint16_t(std::uint8_t(first) | (unsigned(std::uint8_t(second)) << 8));
}

// Conversation (15h) clears the four voices before requesting its SPC.
enum class SoundKind { effect, step, speech, direct, conversation };

// AX is the little-endian resource name. DL includes attenuation in its high bits.
struct Sound {
    std::uint16_t key{};
    std::uint8_t tag{};
    SoundKind kind{};

    static Sound speech(unsigned key) { return {std::uint16_t(key), 0, SoundKind::speech}; }
    static Sound warning(char tens, char units) { return speech(sound_key(tens, units)); }
    static Sound gun(unsigned selector);
};
enum class MusicCue { level, title, volume };
using MusicSink = std::function<void(MusicCue, unsigned)>;

using SoundSink = std::function<void(Sound)>;
}
