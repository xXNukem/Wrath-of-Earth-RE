#include "resources/music.h"

#include "resources/dos_data.h"
#include "resources/rsc_archive.h"

#include <vortex/core/rational_time.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace woe {
namespace {
constexpr unsigned driver_size = 0x254c;
constexpr unsigned first_list = 0x128f;
constexpr std::array<unsigned,7> carriers{3,4,5,11,12,13,19};

void validate(bool valid) {
    if (!valid) throw std::runtime_error("Invalid or unsupported SND.BIN score");
}
}

Music Music::load(RscArchive& archive, const std::filesystem::path& executable, Write sink) {
    std::ifstream file(executable, std::ios::binary);
    Levels levels{};
    file.seekg(dos_data::fs_base + 0x2df0);
    if (!file.read(reinterpret_cast<char*>(levels.data()), levels.size()))
        throw std::runtime_error("Incomplete music selector table");
    return Music(archive.read("SND.BIN", 0, driver_size + 1), levels, std::move(sink));
}

Music::Music(const std::vector<Byte>& data, const Levels& levels, Write sink)
    : levels_(levels), write_(std::move(sink)) {
    validate(write_ && data.size() == driver_size);
    for (const auto id : levels_) validate(id < scores);
    read_patch(data, 0); // Default carrier levels before the first program command.
    for (unsigned id = 0; id < scores; ++id) {
        const auto header = 0x1235 + 15 * id;
        auto& score = scores_[id];
        score.tempo = data[header];
        validate(score.tempo != 0);
        std::optional<Byte> global;
        for (unsigned c = 0; c < score.lines.size(); ++c)
            score.lines[c] = decode(data, dos_data::word(data, header + 1 + 2*c), global);
    }
}

void Music::read_patch(const std::vector<Byte>& data, Byte index) {
    validate(index < patches_.size());
    const auto address = dos_data::word(data, 0x1a2 + 2*index);
    auto& patch = patches_[index];
    validate(address >= 0x222 && address <= 0x4cc && (address - 0x222) % patch.size() == 0);
    std::copy_n(data.begin() + address, patch.size(), patch.begin());
}

// +0840/+084C jump between lists and patterns. Fold untimed pitch and duration
// changes only when the entire decoding state recurs. Keep live program and
// volume changes in order, including repeated writes on successive iterations.
Music::Line Music::decode(const std::vector<Byte>& data, unsigned base, std::optional<Byte>& global) {
    Line line;
    unsigned slot = base;
    Byte duration{}, transpose{}, tune{};
    // Each score sets one constant global transpose before channel zero plays.
    const bool first = !global;
    using State = std::tuple<unsigned, unsigned, Byte, Byte, Byte, bool>;
    std::map<State, std::size_t> seen;
    unsigned budget = driver_size;
    while (true) {
        validate(slot >= first_list);
        const auto entry = seen.emplace(State{base,slot,duration,transpose,tune,global.has_value()}, line.commands.size());
        if (!entry.second) {
            line.repeat = entry.first->second;
            break;
        }
        unsigned pc = dos_data::word(data, slot);
        validate(pc >= first_list);
        while (true) {
            validate(budget != 0);
            --budget;
            const Byte op = data.at(pc++);
            if (op == 0x82) {
                slot += 2;
                if (!dos_data::word(data, slot)) slot = base;
                break;
            }
            if (op == 0x88) {
                base = slot = dos_data::word(data, pc);
                break;
            }
            if (op >= 0xe0) {
                duration = Byte(op - 0xdf);
            } else if (op <= 0x81) {
                validate(duration && global);
                if (op < 0x80) {
                    const Byte pitch = Byte(op + transpose + *global);
                    validate(pitch < 108);
                    const Byte low = Byte(data[0xca + pitch] + tune + 3);
                    const Byte high = data[0x136 + pitch];
                    validate(high < 0x20);
                    line.commands.push_back({Action::note, low, high, duration});
                } else {
                    line.commands.push_back({op == 0x80 ? Action::release : Action::hold, 0, 0, duration});
                }
            } else {
                const Byte arg = data.at(pc++);
                switch (op) {
                case 0x84: transpose = arg; break;
                case 0x85:
                    validate(first && (!global || *global == arg));
                    global = arg;
                    break;
                case 0x86:
                    read_patch(data, arg);
                    line.commands.push_back({Action::program, arg});
                    break;
                case 0x87: line.commands.push_back({Action::level, Byte(arg & 63)}); break;
                case 0x8a: tune = arg; break;
                default: throw std::runtime_error("Unsupported SND.BIN command");
                }
            }
        }
    }

    validate_loop(line);
    return line;
}

void Music::validate_loop(const Line& line) {
    // At most two programs, two level changes and a three-write note
    // per channel fit in 189 writes per row, including the loop seam.
    validate(line.repeat < line.commands.size());
    unsigned writes = 0;
    bool timed = false;
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (auto i = pass ? line.repeat : 0; i < line.commands.size(); ++i) {
            const auto& cmd = line.commands[i];
            if (cmd.duration) {
                if (pass) timed = true;
                writes = 0;
            } else {
                writes += cmd.action == Action::program ? 11 : 1;
                validate(writes <= 24);
            }
        }
    }
    validate(timed);
}

void Music::start(unsigned selector) {
    if (selector >= scores) throw std::invalid_argument("Invalid music selector");
    voices_ = {};
    level_.reset();
    divider_ = 256; // The initial byte is zero before DEC. Subsequent reloads use 5.
    volume_ = 250;
    // +04D7, including the timer probe and waveform enable.
    for (const auto& pair : {std::pair<Byte,Byte>{1,0x20}, {4,0x60}, {4,0x80}, {2,0xff},
                             {4,0x21}, {4,0x60}, {4,0x80}, {8,0}, {0xbd,0x40}})
        write_(pair.first, pair.second);
    select(selector);
}

void Music::release() noexcept {
    for (unsigned c = 0; c < voices_.size(); ++c) write_(Byte(0xb0 + c), voices_[c].high);
    write_(0xb8, 0);
    write_(0xb7, 0);
}

void Music::select(unsigned selector) noexcept {
    release();
    selector_ = selector;
    voices_ = {};
    phase_ = 255;
    set_volume(volume_);
}

void Music::enter_level(unsigned level) {
    const auto id = levels_.at(level);
    if (level_ == level) return;
    level_ = level;
    set_volume(0);
    select(id);
}

void Music::return_to_title() {
    level_.reset();
    select(0);
}

void Music::cycle_volume() {
    adjust_volume(volume_ == 250 ? 0 : volume_ + 25);
}

void Music::adjust_volume(unsigned value) {
    if (value > 250 || value % 25) throw std::invalid_argument("Invalid music volume");
    volume_ = value;
    if (!volume_) release();
    else set_volume(volume_);
}

void Music::set_volume(unsigned volume) noexcept {
    master_ = volume >> 2;
    for (unsigned c = 0; c < voices_.size(); ++c)
        carrier(c, 63 - (patches_[voices_[c].program][3] & 63));
}

void Music::carrier(unsigned channel, unsigned level) noexcept {
    const auto scale = patches_[voices_[channel].program][3] & 0xc0;
    const auto attenuation = std::min(63u, 126 - level - master_);
    write_(Byte(0x40 + carriers[channel]), Byte(scale | attenuation));
}

void Music::program(unsigned channel, Byte index) noexcept {
    voices_[channel].program = index;
    const auto& patch = patches_[index];
    constexpr std::array<unsigned,5> registers{0x60, 0x80, 0x20, 0x40, 0xe0};
    for (unsigned i = 0; i < 10; ++i) {
        const auto offset = carriers[channel] - (i < 5 ? 0 : 3);
        if (i == 3) carrier(channel, 63 - (patch[i] & 63));
        else write_(Byte(registers[i % 5] + offset), patch[i]);
    }
    write_(Byte(0xc0 + channel), patch[10]);
}

void Music::step(unsigned channel) noexcept {
    auto& voice = voices_[channel];
    if (--voice.remaining) return;
    const auto& line = scores_[selector_].lines[channel];
    do {
        const auto& cmd = line.commands[voice.cursor++];
        if (voice.cursor == line.commands.size()) voice.cursor = line.repeat;
        voice.remaining = cmd.duration;
        switch (cmd.action) {
        case Action::program: program(channel, cmd.low); break;
        case Action::level: carrier(channel, cmd.low); break;
        case Action::hold: break;
        case Action::release: write_(Byte(0xb0 + channel), voice.high); break;
        case Action::note:
            write_(Byte(0xb0 + channel), voice.high);
            write_(Byte(0xa0 + channel), cmd.low);
            voice.high = cmd.high;
            write_(Byte(0xb0 + channel), Byte(cmd.high | 0x20));
            break;
        }
    } while (!voice.remaining);
}

void Music::advance() noexcept {
    if (!volume_ || !vortex::advanceFraction(phase_, scores_[selector_].tempo, 256)) return;
    for (unsigned c = 0; c < voices_.size(); ++c) step(c);
}

void Music::interrupt() noexcept {
    if (!volume_ || !divider_ || --divider_) return;
    divider_ = 5;
    advance();
}
}
