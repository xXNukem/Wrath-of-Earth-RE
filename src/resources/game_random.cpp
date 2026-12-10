#include "resources/game_random.h"
#include "resources/rsc_archive.h"
#include <algorithm>
#include <stdexcept>

namespace woe {
GameRandom::GameRandom(const std::filesystem::path& path, RandomTable source) {
    RscArchive archive(path);
    const bool heading=source==RandomTable::actorHeading;
    const auto table=archive.read("N_SETUP.DRV",heading ? 0xda23 : 0xd623,table_.size());
    const auto seed=archive.read("00.DAT",heading ? 6 : 2,2);
    if (table.size()!=table_.size() || seed.size()!=2)
        throw std::runtime_error("Incomplete original random table or seed");
    std::copy(table.begin(),table.end(),table_.begin());
    index_=seed[0] | (unsigned(seed[1])<<8);
}
}
