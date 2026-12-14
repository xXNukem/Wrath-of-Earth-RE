#include "reference_digest.h"
#include "test_check.h"

#include "app/game_audio.h"
#include "resources/music.h"
#include "resources/rsc_archive.h"
#include "resources/sound.h"
#include "resources/sound_bank.h"

#include <SDL3/SDL.h>
#include <vortex/audio/channel_pair.h>
#ifdef VORTEX_HAS_FM
#include <vortex/audio/fm.h>
#endif
#include <vortex/audio/mixer.h>
#include <vortex/audio/sdl_player.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
using Block = std::array<float, SoundBank::block>;
using Path = std::filesystem::path;

Sound cue(const char (&name)[3], std::uint8_t tag, SoundKind kind = SoundKind::effect) {
    return {sound_key(name[0],name[1]), tag, kind};
}

void inventory(const Path& exe, RscArchive& archive, const SoundBank& bank) {
    std::ifstream file(exe, std::ios::binary);
    std::array<std::uint8_t,1024> table;
    file.seekg(0x5f20);
    require(bool(file.read(reinterpret_cast<char*>(table.data()), table.size())), "DOS lookup");
    std::size_t records = 0, signals = 0;
    for (const auto& entry : archive.entries()) {
        if (entry.name.size() != 6 || entry.name.substr(2) != ".SND") continue;
        const auto cues = read_movie_sounds(archive, entry.name.substr(0,2));
        records += cues.size();
        for (std::size_t i = 0; i < cues.size(); ++i) {
            if (!cues[i].key) continue;
            ++signals;
            require(entry.name == "A3.SND" && i == 7 && cues[i].key == sound_key('S','H') &&
                    cues[i].tag == 255 && bank.sample(cues[i]), "Movie cue");
        }
    }
    require(records == 1085 && signals == 1, "Presentation inventory");
    require(bank.first.size() == 245 && bank.samples.size() == 680, "PCM inventory");
    std::size_t bytes = 0;
    for (const auto& [id, first] : bank.first) {
        const auto [kind,key] = id;
        const bool speech = kind == SoundKind::speech;
        const auto suffix = speech ? ".SPC" : kind == SoundKind::step ? ".FST" : ".SMP";
        const std::string name{char(key & 255), char(key >> 8)};
        const auto source = archive.read(name + suffix);
        bytes += source.size();
        for (unsigned k = 0; k < (speech ? 1u : 4u); ++k) {
            const auto& sample = bank.samples.at(first+k);
            require(!sample.loop && sample.gain == 1.f && sample.pcm.size() == source.size(), "PCM length");
            for (std::size_t i = 0; i < source.size(); ++i) {
                const int value = speech ? source[i] : table[4*source[i]+k];
                require(sample.pcm[i] * (speech ? 128 : 512) + 128 == value, "Incorrect sample");
            }
        }
    }
    require(bytes == 7579431 && !bank.sample(cue("XX",255)), "Sample total and missing key");
}

void malformed(const Path& exe) {
    using Bytes = std::vector<std::uint8_t>;
    const Path fixture = "im028-invalid.rsc";
    const auto reject = [&](std::string_view name, const Bytes& data) {
        Bytes header(27);
        header[0] = 1;
        header[10] = 27;
        for (unsigned i = 0; i < 4; ++i) header[2+i] = std::uint8_t(data.size() >> (8*i));
        std::copy(name.begin(), name.end(), header.begin()+14);
        std::ofstream out(fixture, std::ios::binary);
        out.write(reinterpret_cast<const char*>(header.data()),header.size());
        if (!data.empty()) out.write(reinterpret_cast<const char*>(data.data()),data.size());
        out.close();
        require(bool(out), "Write malformed sample");
        RscArchive archive(fixture);
        woe_test::expect_rejection<std::runtime_error>([&] {
            if (name == "A3.SND") read_movie_sounds(archive,"A3");
            else SoundBank::load(archive,exe);
        }, "Accepted invalid sound data");
    };
    reject("A3.SND", {1,2});
    reject("A3.SND", {1,2,3});
    reject("00.SPC", {128});
    reject("00.FST", {});
    reject("G0.SMP", Bytes(65537));
    Bytes bad(80);
    bad[0] = 1;
    bad[14] = 5;
    bad[16] = 1;
    const std::string_view marker = "SCRS";
    std::copy(marker.begin(),marker.end(),bad.begin()+76);
    reject("GE.SMP",bad);
    std::filesystem::remove(fixture);
}

void compare(GameAudio& audio, const Path& root, const char* name, std::uint64_t expected) {
    Block pcm;
    audio.render(pcm.data(),137);
    audio.render(pcm.data()+137,263);
    std::ifstream input;
    if (!root.empty()) input.open(root / (std::string(name)+".dma"), std::ios::binary);
    woe_test::Digest hash;
    for (float sample : pcm) {
        const float value = 128 + 128*sample;
        require(value >= 0 && value <= 255 && value == int(value), "Non-DOS sample");
        hash.byte(unsigned(value));
        if (!root.empty()) require(input.get() == int(value), "DOSBox-X byte mismatch");
    }
    if (!root.empty()) require(input.get() == -1, "DOSBox-X capture size");
    if (hash.value != expected) throw std::runtime_error(std::string("Block mismatch ") + name);
}

void references(SoundBank bank, const Path& root) {
    const auto step = cue("00",0xd4,SoundKind::step);
    const auto door = cue("DO",0xd6);
    const auto ge = cue("GE",0xf2);
    const auto low = cue("SK",0xc1);
    const auto high = cue("SK",0xff);
    const auto alarm = Sound::warning('1','1');
    const auto ir = Sound::warning('0','7');

    // The debugger moved both cursors to N-13. Limit only the two test
    // windows, retaining the complete original bank for the other cases.
    SoundBank tails;
    for (const auto sound : {alarm, door}) {
        const auto& pcm = bank.samples.at(*bank.sample(sound)).pcm;
        tails.first[{sound.kind,sound.key}] = tails.samples.size();
        const auto end = tails.samples.size() + (sound.kind == SoundKind::speech ? 1 : 4);
        tails.samples.resize(end);
        tails.samples.back().pcm.assign(pcm.end()-13, pcm.end());
    }

    GameAudio audio(std::move(bank));
    Block buffer;
    require(audio.play(Sound::speech(sound_key('A','L'))) && !audio.play(door), "AL blocks DO");
    for (int i = 0; i < 38; ++i) audio.render(buffer.data(),buffer.size());
    compare(audio,root,"first",0x5a39dc02efd4e243ULL);
    audio.close();
    require(audio.play(ge), "GE");
    compare(audio,root,"prefix",0x18d37754658daedeULL);
    require(audio.play(ge) && audio.play(cue("GE",0xf1)) && audio.play(door) && audio.play(step), "Overlap");
    compare(audio,root,"multi",0xcda2c722e241b3c0ULL);
    require(!audio.play(low) && audio.play(high), "FST in slot 3");
    compare(audio,root,"priority",0x74db968023ee8684ULL);
    audio.close();
    for (const auto tag : {0xf2,0xf2,0xb2,0xb2,0x72,0x32})
        require(audio.play(cue("E2",std::uint8_t(tag))), "Spatial admission");
    compare(audio,root,"space",0xdd844ea9f0712988ULL);
    require(audio.play(ir), "SPC replacement");
    compare(audio,root,"switch",0xf270c1c87c9fdc7cULL);
    require(!audio.play(ir) && audio.play(alarm) && !audio.play(Sound::warning('1','2')), "SPC lock");
    compare(audio,root,"lock",0x53d3bb896d2313f4ULL);
    audio.close();
    require(audio.play(step) && audio.play(cue("G0",255)) && audio.play(cue("G1",255)) &&
            audio.play(cue("G2",255)) && audio.play(low), "FST in slot 0");
    compare(audio,root,"step",0x2534b490f41adcd4ULL);
    require(audio.play(high) && audio.play(cue("GE",255)), "Equal priority substitution");

    GameAudio tail(std::move(tails));
    require(tail.play(alarm), "SPC tail");
    compare(tail,root,"spctail",0x8ce81e42752d2c65ULL);
    require(!tail.play(door), "Early SPC release");
    tail.render(buffer.data(),buffer.size());
    require(tail.play(door), "SPC release");
    compare(tail,root,"smpend",0x0c147f077c8b1e65ULL);
    std::cout << "10/10 DOS blocks, 4000 frames" << (root.empty() ? " (digests)" : " (bytes + digests)") << '\n';
}

void boundaries() {
    const auto key = sound_key('0','7');
    SoundBank bank;
    bank.first[{SoundKind::speech, key}] = 0;
    bank.samples.emplace_back().pcm.assign(SoundBank::block, 0.5f);
    bank.first[{SoundKind::speech, sound_key('1','1')}] = 1;
    bank.samples.emplace_back().pcm.assign(SoundBank::block, -0.5f);
    const Sound direct{sound_key('S','H'), 0xff, SoundKind::direct};
    bank.first[{SoundKind::effect, direct.key}] = 2;
    for (unsigned i = 0; i < 4; ++i) bank.samples.emplace_back().pcm.assign(SoundBank::block, 0.125f);
    GameAudio audio(std::move(bank));
    Block buffer;
    require(audio.play(Sound::speech(key)), "Whole block");
    audio.render(buffer.data(),1);
    require(audio.play(Sound::warning('1','1')), "Mid-block interrupt");
    audio.pause(true);
    audio.render(buffer.data(),buffer.size());
    require(std::all_of(buffer.begin(),buffer.end(),[](float v){return v == 0;}), "Pause");
    audio.pause(false);
    audio.render(buffer.data(),buffer.size());
    require(buffer[0]==0.5f && buffer[398]==0.5f && buffer[399]==-0.5f, "IRQ boundary");
    require(!audio.play(Sound::speech(key)), "11 lock through final block");
    audio.render(buffer.data(),buffer.size());
    require(buffer[398]==-0.5f && buffer[399]==0.5f && audio.play(Sound::speech(key)),
            "Empty IRQ retains the alternate buffer");
    audio.close();
    require(audio.play(Sound::speech(key)) && audio.play(direct), "Direct admission during SPC");
    audio.render(buffer.data(),buffer.size());
    require(buffer.front()==0.5f && buffer.back()==0.5f, "SPC alone advances");
    audio.render(buffer.data(),buffer.size());
    require(buffer.front()==0 && buffer.back()==0, "Closed device retained DMA history");
    audio.render(buffer.data(),buffer.size());
    require(buffer.front()==0.125f && buffer.back()==0.125f, "Direct cue after SPC");

    audio.close();
    require(audio.play(Sound::warning('1','1')) && audio.play(direct), "Locked SPC and pending SH");
    audio.render(buffer.data(),137);
    require(!audio.play(Sound::speech(key)), "Ordinary SPC bypassed the lock");
    require(audio.play({key, 0, SoundKind::conversation}), "15h must interrupt 11");
    audio.render(buffer.data(),buffer.size());
    require(buffer[262]==-0.5f && buffer[263]==0.5f, "Conversation boundary");
    audio.render(buffer.data(),buffer.size());
    audio.render(buffer.data(),buffer.size());
    require(buffer.back()==0, "Cancelled SH resumed");
    require(audio.play(direct) && audio.play({0, 0, SoundKind::conversation}), "Silent 15h");
    audio.render(buffer.data(),buffer.size());
    require(std::all_of(buffer.begin(),buffer.end(),[](float v){return v == 0;}), "15h left an effect");
}

// Compare every frame, including the unused tail of the last block and a
// long idle period. Reads straddle both DMA blocks and whole sample ends.
void sustained_output(const SoundBank& bank) {
    GameAudio audio(bank);
    const auto shot = Sound::gun(0);
    const auto speech = Sound::speech(sound_key('A','L'));
    const auto& gun = bank.samples.at(bank.sample(shot).value()).pcm;
    const auto& al = bank.samples.at(bank.sample(speech).value()).pcm;
    const auto check = [&](std::size_t count, const auto& expected) {
        std::array<float,1025> output{};
        constexpr std::array<std::size_t,6> sizes{294,293,1,799,1025,137};
        std::size_t pos = 0, read = 0;
        while (pos < count) {
            const auto n = std::min(count-pos,sizes[read++ % sizes.size()]);
            audio.render(output.data(),n);
            for (std::size_t i = 0; i < n; ++i)
                require(output[i]==expected(pos+i), "Stalled or repeated PCM");
            pos += n;
        }
    };
    const auto single = [&](std::size_t i) {
        return i < gun.size() ? std::floor(gun[i]*128.f)/128.f : 0.f;
    };
    require(audio.play(shot), "Isolated sample");
    check(400000,single);
    for (int i = 0; i < 32; ++i) {
        require(audio.play(shot), "Consecutive shot");
        check(5600,single);
    }
    require(audio.play(speech), "SPC after burst");
    check(400000,[&](std::size_t i) {
        if (i < al.size()) return al[i];
        if (i >= 50800 && i < 51200) return al[i-800]; // One untouched DMA buffer.
        return 0.f;
    });

    for (const auto sound : {shot,cue("DC",0x94),cue("I6",0x1e),cue("01",0xd4,SoundKind::step)})
        require(audio.play(sound), "Four voices");
    require(!audio.play(cue("I0",1)), "Occupied slots");
    Block block;
    audio.render(block.data(),block.size());
    require(audio.play({speech.key,0,SoundKind::conversation}), "Conversation over effects");
    audio.render(block.data(),block.size());
    require(std::equal(block.begin(),block.end(),al.begin()), "Interrupted effects in conversation");
    require(audio.play({0,0,SoundKind::conversation}), "End conversation");
    check(400000,[](std::size_t){ return 0.f; });
    require(audio.play(shot), "Channel reuse");
    check(400000,single);
}

#ifdef VORTEX_HAS_FM
void music_output(RscArchive& archive, const Path& exe, const SoundBank& bank) {
    constexpr unsigned rate = vortex::audio::FmSynth::sampleRate;
    constexpr unsigned seconds = 12;
    const auto listen = [&](unsigned selector, unsigned fps) {
        GameAudio audio({});
        audio.load_music(archive, exe, selector);
        std::vector<float> signal(rate * seconds);
        std::size_t offset = 0;
        for (unsigned frame = 1; frame <= fps * seconds; ++frame) {
            const auto end = frame * rate / fps;
            audio.render(signal.data() + offset, end - offset);
            offset = end;
        }
        require(std::all_of(signal.begin(), signal.end(), [](float v) { return std::abs(v) < 1.f; }),
                "Invalid FM amplitude");
        const auto first = std::find_if(signal.begin(), signal.end(), [](float v) { return v != 0; });
        require(first >= signal.begin() + 49700 && first < signal.begin() + 50200, "Initial PIT wait");
        return signal;
    };
    // Native regression only. These are ymfm samples, independent of the
    // register oracle and the separate DOSBox-X acoustic comparison.
    constexpr std::array<std::uint64_t,Music::scores> expected{
        0x1af6fe99b2a8659fULL, 0xbfb08769ec79de60ULL, 0x9d36d8e5c53aa174ULL,
        0xd2b7d93ef519aa29ULL, 0x342b4989f91ce598ULL, 0x121ce115760b9879ULL};
    for (unsigned id = 0; id < Music::scores; ++id) {
        const auto signal = listen(id, 12);
        require(signal == listen(id, 144), "FM depends on callback boundaries");
        woe_test::Digest digest;
        for (const float v : signal) digest.word(std::uint16_t(std::lround(32768 * v / .6)));
        require(digest.value == expected[id], "Native FM changed");
    }

    GameAudio combined(bank);
    GameAudio pcm(bank);
    GameAudio fm({});
    combined.load_music(archive, exe);
    fm.load_music(archive, exe);
    for (auto* audio : {&combined, &fm}) {
        audio->music(MusicCue::level, 0);
        std::array<float, 4096> paused{};
        audio->pause(true);
        audio->render(paused.data(), paused.size());
        require(std::all_of(paused.begin(), paused.end(), [](float v){return v == 0;}), "Focus pause");
        audio->pause(false);
    }
    std::vector<float> music(rate * seconds), mix(rate * seconds);
    std::vector<float> original(SoundBank::rate * seconds);
    const auto play = [&](Sound sound) {
        require(combined.play(sound) && pcm.play(sound), "Digital admission with FM");
    };
    for (unsigned second = 0; second < seconds; ++second) {
        if (second == 1) play(Sound::speech(sound_key('A','L')));
        if (second == 7) {
            play(cue("00",0xd4,SoundKind::step));
            play(cue("G0",255));
            play(cue("G1",255));
            play(cue("DO",0xf1));
        }
        if (second == 9) {
            combined.music(MusicCue::level, 5);
            fm.music(MusicCue::level, 5);
        }
        pcm.render(original.data() + second * SoundBank::rate, SoundBank::rate);
        combined.render(mix.data() + second * rate, rate);
        fm.render(music.data() + second * rate, rate);
    }
    std::array<unsigned,4> overlap{};
    for (std::size_t i = 0; i < mix.size(); ++i) {
        const auto position = std::uint64_t(i) * SoundBank::rate;
        const auto index = position / rate;
        const float fraction = float(position % rate) / rate;
        const float previous = index ? original[index-1] : 0;
        const float digital = previous + (original[index] - previous) * fraction;
        require(std::abs(mix[i] - (music[i] + .4f * digital)) < 0.000001f, "FM or PCM discontinuity");
        const auto second = i / rate;
        if (second >= 1 && second <= 4 && music[i] && digital) ++overlap[second - 1];
    }
    // AL includes a long quiet interval. Check each of its four seconds
    // alongside the sample-by-sample comparison above, including the gaps.
    for (const auto count : overlap) require(count > 0, "SPC interrupted FM");
}
#endif

void device(SoundBank bank) {
    std::string error;
    const auto tone = cue("SK",255);
    const auto index = bank.sample(tone).value();
    vortex::audio::ChannelPlayer<4> player({1,0,1.f});
    const std::array<vortex::audio::ChannelCue,1> commands{{{3,0,{}}}};
    require(!player.cues(commands), "Closed ChannelPlayer");
    require(SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy"), "Select dummy SDL audio");
    require(player.open(SoundBank::rate,1.f,{bank.samples[index]},error), "Open ChannelPlayer");
    player.pause(true);
    require(player.cues(commands) && player.active(3), "Paused cue");
    player.pause(false);
    for (int i = 0; i < 200 && player.active(3); ++i) SDL_Delay(10);
    require(!player.active(3), "ChannelPlayer did not drain");
    player.close();

    GameAudio audio(std::move(bank));
    require(SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"im028-invalid"), "Select missing SDL driver");
    require(!audio.open(error) && !error.empty(), "Missing audio device");
    require(SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy"), "Restore dummy SDL audio");
    for (int attempt = 0; attempt < 2; ++attempt) {
        require(audio.open(error), "Open GameAudio");
        audio.pause(true);
        require(audio.play(Sound::warning('1','1')) && !audio.play(tone), "Exclusive paused SPC");
        audio.pause(false);
        bool finished = false;
        for (int i = 0; i < 300 && !finished; ++i) {
            SDL_Delay(10);
            finished = audio.play(tone);
        }
        require(finished, "GameAudio did not release SPC");
        audio.close();
    }
}
}

int main(int argc, char** argv) try {
    if (argc < 3 || argc > 4) return 2;
    const Path root(argv[1]);
    RscArchive archive(root/"WOE.RSC");
    const auto exe = root/"WOE.EXE";
    auto bank = SoundBank::load(archive, exe);
    if (std::string_view(argv[2]) == "device") {
        device(std::move(bank));
#ifdef VORTEX_HAS_FM
        GameAudio music({});
        music.load_music(archive, exe, 3);
        std::string error;
        require(SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"im029-invalid"), "Set missing audio driver");
        require(!music.open(error) && !error.empty(), "FM missing device");
        require(SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy"), "Restore dummy driver");
        for (int i = 0; i < 2; ++i) {
            require(music.open(error), "FM device open");
            music.pause(true);
            music.music(MusicCue::level, 5);
            music.pause(false);
            SDL_Delay(50);
            music.close();
        }
#endif
    } else {
#ifdef VORTEX_HAS_FM
        music_output(archive, exe, bank);
#endif
        malformed(exe);
        inventory(exe,archive,bank);
        boundaries();
        sustained_output(bank);
        references(std::move(bank),argc == 4 ? Path(argv[3]) : Path{});
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
