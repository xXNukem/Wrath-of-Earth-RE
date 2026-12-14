#include "resources/sound_bank.h"
#include "resources/dos_data.h"
#include "resources/rsc_archive.h"

#include <vortex/audio/mixer.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace woe {
namespace {
using Bytes = std::vector<std::uint8_t>;

void check_pcm(const Bytes& data, SoundKind kind) {
    const bool speech = kind == SoundKind::speech;
    if (data.empty() || (speech && data.size() == 1) || data.size() > (speech ? 5u : 1u) * 65536)
        throw std::runtime_error("Invalid DOS sample length");
    // SCRS is embedded PCM in this game. Never use its internal name, loop or rate.
    if (data.size() >= 80 && dos_data::dword(data, 76) == 0x53524353 &&
        (data[0] != 1 || dos_data::word(data, 14) != 5 || dos_data::dword(data, 16) != data.size()-80))
        throw std::runtime_error("Inconsistent SCRS length or header");
}

bool valid_key(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z');
}
}

Sound Sound::gun(unsigned selector) {
    constexpr std::string_view digits = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (selector >= digits.size()) return {};
    return {sound_key('G', digits[selector]), 0xf2};
}

std::vector<Sound> read_movie_sounds(RscArchive& archive, std::string_view movie) {
    const auto name = std::string(movie) + ".SND";
    const auto* entry = archive.find(name);
    if (!entry) return {};
    if (!entry->size || entry->size % 3 || entry->size > 65536)
        throw std::runtime_error("Invalid presentation sound records");
    const auto bytes = archive.read(name);
    std::vector<Sound> result;
    result.reserve(bytes.size()/3);
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        const auto key = dos_data::word(bytes, i);
        if (key && (!valid_key(char(bytes[i])) || !valid_key(char(bytes[i+1]))))
            throw std::runtime_error("Invalid presentation sound key");
        result.push_back({key, bytes[i+2], SoundKind::direct});
    }
    return result;
}

SoundBank SoundBank::load(RscArchive& archive, const std::filesystem::path& executable) {
    std::ifstream file(executable, std::ios::binary);
    std::array<std::uint8_t, 1024> table;
    file.seekg(0x5f20); // CS:5900, four unsigned translations per input byte.
    if (!file.read(reinterpret_cast<char*>(table.data()), table.size()))
        throw std::runtime_error("Incomplete Sound Blaster attenuation table");

    SoundBank bank;
    for (const auto& entry : archive.entries()) {
        const std::string_view name = entry.name;
        if (name.size() != 6) continue;
        const auto suffix = name.substr(2);
        SoundKind kind;
        if (suffix == ".SMP") kind = SoundKind::effect;
        else if (suffix == ".FST") kind = SoundKind::step;
        else if (suffix == ".SPC") kind = SoundKind::speech;
        else continue;

        // Bound the preloaded bank to the verified RSC-007/008 inventory.
        if (bank.first.size() >= 245) throw std::runtime_error("Too many DOS sound resources");
        const auto id = std::make_pair(kind, sound_key(name[0], name[1]));
        if (!valid_key(name[0]) || !valid_key(name[1]) || !bank.first.emplace(id, bank.samples.size()).second)
            throw std::runtime_error("Invalid or duplicate sound resource " + entry.name);
        const bool speech = kind == SoundKind::speech;
        const auto data = archive.read(name, 0, (speech ? 5u : 1u) * 65536 + 1);
        check_pcm(data, kind);
        // Pre-scale each column by 1/4. Even four simultaneous full-scale
        // samples fit the Vortex range. SPC bypasses the table and division.
        for (unsigned column = 0; column < (speech ? 1u : 4u); ++column) {
            auto& pcm = bank.samples.emplace_back().pcm;
            pcm.reserve(data.size());
            for (const auto value : data) {
                pcm.push_back(speech ? (value - 128) / 128.f : (table[4*value + column] - 128) / 512.f);
            }
        }
    }
    return bank;
}

std::optional<std::size_t> SoundBank::sample(Sound sound) const {
    const auto kind = sound.kind == SoundKind::direct ? SoundKind::effect : sound.kind;
    const auto found = first.find({kind, sound.key});
    if (found == first.end()) return {};
    return found->second + (kind == SoundKind::speech ? 0u : unsigned(sound.tag >> 6));
}
}
