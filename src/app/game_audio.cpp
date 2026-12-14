#include "app/game_audio.h"

#include "resources/music.h"

#include <vortex/audio/channel_pair.h>
#include <vortex/audio/mixer.h>
#ifdef VORTEX_HAS_FM
#include <vortex/audio/fm.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace woe {
GameAudio::GameAudio(SoundBank bank) : bank_(std::move(bank)) {
    mixer_.setSamples(std::move(bank_.samples));
}

#ifdef VORTEX_HAS_FM
void GameAudio::load_music(RscArchive& archive, const std::filesystem::path& exe, unsigned selector) {
    if (output_.ready() || music_) throw std::logic_error("Music already configured or device running");
    if (selector >= Music::scores) throw std::invalid_argument("Invalid music selector");
    auto score = Music::load(archive, exe, [this](Music::Byte reg, Music::Byte value) noexcept {
        if (!fm_->write(reg, value)) overflow_ = true;
    });
    configure_fm();
    music_.emplace(std::move(score));
    initialSelector_ = selector;
    music_->start(selector);
}

void GameAudio::configure_fm() {
    // Measured mean spacing at 445C:0562. Reserve headroom for the DOSBox-X
    // FM/PCM gain ratio before a single SDL conversion to the device rate.
    const vortex::audio::FmConfig config{Music::pit_hz, Music::pit_divisor, 49, SoundBank::rate, .6f, .4f};
    fm_.emplace(config);
    overflow_ = false;
}

void GameAudio::music(MusicCue cue, unsigned level) {
    if (!fm_) return;
    bool failed = false;
    const auto apply = [&] {
        switch (cue) {
        case MusicCue::level: music_->enter_level(level); break;
        case MusicCue::title: music_->return_to_title(); break;
        case MusicCue::volume: music_->cycle_volume(); break;
        }
        failed = overflow_;
    };
    if (output_.ready()) {
        if (!output_.withLock(apply)) throw std::runtime_error("Cannot lock music stream");
    } else {
        apply();
    }
    if (failed) throw std::runtime_error("FM write queue full");
}
#endif

bool GameAudio::open(std::string& error) {
    if (output_.ready()) close();
    else reset_pcm();
    int rate = SoundBank::rate;
#ifdef VORTEX_HAS_FM
    if (music_) {
        if (!fm_) {
            configure_fm();
            music_->start(initialSelector_);
        }
        rate = vortex::audio::FmSynth::sampleRate;
    }
#endif
    return output_.open(rate, 1.f, [](void* context, float* buffer, int frames) noexcept {
        static_cast<GameAudio*>(context)->mix(buffer, std::size_t(frames));
    }, this, error);
}

void GameAudio::close() {
    output_.close();
#ifdef VORTEX_HAS_FM
    fm_.reset();
#endif
    reset_pcm();
}

void GameAudio::reset_pcm() {
    clear_voices();
    blocks_ = {};
    current_ = 0;
    cursor_ = SoundBank::block;
    paused_ = false;
}

void GameAudio::clear_voices() {
    for (unsigned i = 0; i < voices_.size(); ++i) mixer_.replace(i, {});
    waiting_ = {};
    speech_ = 0;
    publishedVoice_.store(0,std::memory_order_relaxed);
}

void GameAudio::volume(unsigned effects, unsigned music, bool clear) {
    if (effects > 10 || music > 10) throw std::invalid_argument("Invalid audio volume");
    const auto apply = [&] {
        if (clear) {
            clear_voices();
            blocks_ = {};
            cursor_ = SoundBank::block;
        }
        gain_ = float(effects) / 10.f;
#ifdef VORTEX_HAS_FM
        if (music_ && music_->volume() != music * 25) music_->adjust_volume(music * 25);
#endif
    };
    if (!output_.ready()) apply();
    else if (!output_.withLock(apply)) throw std::runtime_error("Cannot lock volume controls");
}

void GameAudio::pause(bool paused) {
    if (paused_ == paused) return;
    if (output_.ready()) output_.pause(paused);
    paused_ = paused;
}

std::optional<unsigned> GameAudio::choose_channel(std::uint8_t tag) const {
    for (unsigned i = 0; i < voices_.size(); ++i)
        if (!mixer_.active(i) && !waiting_[i] && !(speech_ && i == 0)) return i;

    // 89CCh tests the same FST descriptor four times without advancing EBX.
    if (voices_[0].kind == SoundKind::step) return 0;
    for (const unsigned limit : {64u, 128u, 192u, 256u}) {
        for (unsigned i = speech_ ? 1 : 0; i < voices_.size(); ++i)
            if (voices_[i].tag < limit && tag >= voices_[i].tag) return i;
    }
    return {};
}

bool GameAudio::play(Sound sound) {
    const bool conversation = sound.kind == SoundKind::conversation;
    if (conversation) sound.kind = SoundKind::speech;
    const auto sample = bank_.sample(sound);
    bool accepted = false;
    const auto apply = [&] {
        // 6F3Eh clears even a locked 11. By 7311h the IRQ has released B252.
        if (conversation) clear_voices();
        accepted = sample ? admit(sound, *sample) : conversation && !sound.key;
    };
    if (output_.ready()) {
        if (!output_.withLock(apply)) return false;
    } else {
        apply();
    }
    return accepted;
}

bool GameAudio::admit(Sound sound, std::size_t sample) {
    const bool speech = sound.kind == SoundKind::speech;
    if (speech_) {
        if (speech && (speech_ == sound.key || speech_ == sound_key('1','1'))) return false;
        if (!speech && sound.kind != SoundKind::direct) return false;
    }
    if (sound.kind == SoundKind::direct) sound.kind = SoundKind::effect;
    const auto target = speech ? std::optional<unsigned>{0} : choose_channel(sound.tag);
    if (!target) return false;

    for (unsigned i = 0; i < voices_.size(); ++i) {
        if (i == *target) continue;
        const auto& old = voices_[i];
        const bool duplicate = old.kind == sound.kind && old.key == sound.key && old.tag == sound.tag;
        if (speech || duplicate) {
            mixer_.replace(i, {});
            waiting_[i].reset();
        }
    }
    if (speech_ && !speech) waiting_[*target] = sample;
    else if (!start(*target, sample)) return false;
    voices_[*target] = sound;
    if (speech) speech_ = sound.key;
    return true;
}

bool GameAudio::start(unsigned channel, std::size_t sample) {
    vortex::audio::PlayOptions once;
    once.useSampleLoop = false;
    const std::array<vortex::audio::ChannelCue, 1> commands{{{channel, sample, once}}};
    return mixer_.cues(commands);
}

void GameAudio::render(float* samples, std::size_t count) {
    if (output_.ready()) throw std::logic_error("Cannot render while the audio device is running");
    if (paused_) std::fill_n(samples, count, 0.f);
    else mix(samples, count);
}

void GameAudio::mix(float* samples, std::size_t count) noexcept {
#ifdef VORTEX_HAS_FM
    if (fm_) {
        fm_->render(samples, count, this, [](void* context) noexcept {
            static_cast<GameAudio*>(context)->music_->interrupt();
        }, [](void* context) noexcept {
            float sample;
            static_cast<GameAudio*>(context)->produce(&sample, 1);
            return sample;
        });
        return;
    }
#endif
    produce(samples, count);
}

void GameAudio::prepare_block() noexcept {
    current_ ^= 1; // 6314h alternates the two DMA buffers.
    cursor_ = 0;
    const bool finished = speech_ && !mixer_.active(0);
    publishedVoice_.store(finished ? 0 : speech_,std::memory_order_relaxed);
    if (finished) {
        // 643Bh releases SPC without writing ES. The selected buffer still
        // holds the block prepared two interrupts ago.
        speech_ = 0;
        for (unsigned i = 1; i < waiting_.size(); ++i) {
            if (waiting_[i]) start(i, *waiting_[i]);
            waiting_[i].reset();
        }
        return;
    }
    auto& block = blocks_[current_];
    mixer_.render(block.data(), block.size());
    for (float& value : block) value = std::floor(value * 128.f) / 128.f;
}

void GameAudio::produce(float* samples, std::size_t count) noexcept {
    while (count) {
        if (cursor_ == SoundBank::block) prepare_block();
        const auto& block = blocks_[current_];
        const auto copied = std::min(count, block.size() - cursor_);
        if (gain_ == 1.f) samples = std::copy_n(block.data() + cursor_, copied, samples);
        else samples = std::transform(block.data() + cursor_, block.data() + cursor_ + copied, samples,
                                      [this](float value) { return value * gain_; });
        cursor_ += copied;
        count -= copied;
    }
}
}
