#include "resources/game_random.h"
#include "resources/dos_data.h"
#include "resources/rsc_archive.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <stdexcept>

namespace woe {
namespace {
vortex::math::ByteCycle<1024> readStream(const std::filesystem::path& path,RandomTable source) {
    std::array<std::uint8_t,1024> bytes;
    RscArchive archive(path);
    const bool heading=source==RandomTable::actorHeading;
    const auto table=archive.read("N_SETUP.DRV",heading ? 0xda23 : 0xd623,bytes.size());
    const auto seed=archive.read("00.DAT",heading ? 6 : 2,2);
    if (table.size()!=bytes.size() || seed.size()!=2)
        throw std::runtime_error("Incomplete original random table or seed");
    std::copy(table.begin(),table.end(),bytes.begin());
    return {bytes,dos_data::word(seed, 0)};
}
}
GameRandom::GameRandom(const std::filesystem::path& path,RandomTable source)
    : ByteCycle(readStream(path,source)) {}
}
