#pragma once

#include "resources/music.h"
#include "resources/sound.h"
#include "resources/sound_bank.h"

#include <vortex/audio/channel_pair.h>
#include <vortex/audio/sdl_player.h>
#ifdef VORTEX_HAS_FM
#include <vortex/audio/fm.h>
#endif

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace woe {
// Single control thread. The same DOS policy runs offline and under the
// OutputStream lock. The callback never borrows a level or an RSC archive.
class GameAudio {
public:
    explicit GameAudio(SoundBank bank);
#ifdef VORTEX_HAS_FM
    // Configure before opening. The initial selector is also used for standalone audition.
    void load_music(RscArchive&, const std::filesystem::path&, unsigned selector = 0);
    void music(MusicCue, unsigned level = 0);
#endif
    bool open(std::string& error);
    void close();
    void pause(bool paused);
    // Control thread, volume in tenths. The DOS menu discards pending effects.
    void volume(unsigned effects, unsigned music, bool clear = false);
    bool play(Sound);
    // SPC being delivered at the PCM source rate, before device buffering.
    std::uint16_t current_voice() const noexcept { return publishedVoice_.load(std::memory_order_relaxed); }
    // Offline reference output only, before device conversion.
    void render(float* samples, std::size_t count);
private:
    SoundBank bank_;
    vortex::audio::ChannelMixer<4> mixer_{{1, 0, 1.f}};
    std::array<Sound, 4> voices_{};
    // 879Bh admits cues during SPC, but 6400h advances only voice zero.
    std::array<std::optional<std::size_t>, 4> waiting_{};
    std::uint16_t speech_{};
    static_assert(std::atomic<std::uint16_t>::is_always_lock_free);
    std::atomic<std::uint16_t> publishedVoice_{0};
    std::array<std::array<float, SoundBank::block>, 2> blocks_{};
    unsigned current_{};
    std::size_t cursor_ = SoundBank::block;
    float gain_ = 1.f;
    bool paused_{};
    void reset_pcm();
    void clear_voices();
    void prepare_block() noexcept;
    std::optional<unsigned> choose_channel(std::uint8_t tag) const;
    bool admit(Sound, std::size_t sample);
    bool start(unsigned channel, std::size_t sample);
    void produce(float*, std::size_t) noexcept;
    void mix(float*, std::size_t) noexcept;
#ifdef VORTEX_HAS_FM
    std::optional<vortex::audio::FmSynth> fm_;
    std::optional<Music> music_;
    unsigned initialSelector_{};
    bool overflow_{};
    void configure_fm();
#endif
    vortex::audio::OutputStream output_; // Close before releasing the callback context.
};
}
