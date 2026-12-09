#include "resources/game_random.h"
#include "resources/rsc_archive.h"
#include <algorithm>
#include <stdexcept>

namespace woe {
GameRandom::GameRandom(const std::filesystem::path& path) {
    RscArchive archive(path);
    const auto table=archive.read("N_SETUP.DRV",0xd623,table_.size());
    const auto header=archive.read("00.DAT",0,4);
    if (table.size()!=table_.size() || header.size()!=4)
        throw std::runtime_error("Incomplete original random table or seed");
    std::copy(table.begin(),table.end(),table_.begin());
    index_=header[2] | (unsigned(header[3])<<8);
}
}
