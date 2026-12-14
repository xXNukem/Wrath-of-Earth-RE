#include "resources/actor_catalog.h"
#include "resources/dos_data.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace woe {
ActorCatalog ActorCatalog::load(const std::filesystem::path& executable) {
    constexpr unsigned directory = 0x4abc;
    constexpr unsigned first = 0x544a, end = 0x5786;
    std::ifstream file(executable, std::ios::binary);
    std::array<std::uint8_t,26> offsets;
    file.seekg(dos_data::fs_base + directory);
    if (!file.read(reinterpret_cast<char*>(offsets.data()), offsets.size()))
        throw std::runtime_error("Incomplete actor catalog directory");
    const auto offset = [&](unsigned level) {
        return dos_data::word(offsets, 2 * level);
    };
    ActorCatalog result;
    for (unsigned level=0; level<result.levels_.size(); ++level) {
        const unsigned begin=offset(level), next=offset(level+1);
        if (begin < first || next > end || next < begin || (next-begin)%12)
            throw std::runtime_error("Invalid actor profile range");
        file.seekg(dos_data::fs_base + begin);
        auto& profiles=result.levels_[level];
        for (unsigned pos=begin; pos<next; pos+=12) {
            ActorProfile profile;
            if (!file.read(reinterpret_cast<char*>(profile.raw.data()), profile.raw.size()))
                throw std::runtime_error("Incomplete actor profile");
            if (std::any_of(profiles.begin(),profiles.end(),[&](const auto& other) {
                    return other.sprite_base()==profile.sprite_base();
                }))
                throw std::runtime_error("Duplicate actor sprite base in level");
            profiles.push_back(profile);
        }
    }
    file.seekg(dos_data::fs_base + 0x5871);
    if (!file.read(reinterpret_cast<char*>(result.bearings_.data()), result.bearings_.size()) ||
        !file.read(reinterpret_cast<char*>(result.sectors_.data()), result.sectors_.size()) ||
        !file.read(reinterpret_cast<char*>(result.visibility_.data()),result.visibility_.size()))
        throw std::runtime_error("Incomplete actor direction or visibility tables");
    result.shots_=read_projectile_catalog(file);
    file.seekg(dos_data::fs_base + 0x5440);
    std::array<std::uint8_t,10> contacts;
    if (!file.read(reinterpret_cast<char*>(contacts.data()),contacts.size()))
        throw std::runtime_error("Incomplete contact attack table");
    for (unsigned i=0;i<result.contactArguments_.size();++i)
        result.contactArguments_[i]=dos_data::word(contacts, 2 * i);
    return result;
}

const ActorProfile& ActorCatalog::profile(unsigned level, unsigned spriteBase) const {
    const auto& list=profiles(level);
    const auto found=std::find_if(list.begin(),list.end(),[&](const auto& p) {
        return p.sprite_base()==spriteBase;
    });
    if (found==list.end()) throw std::runtime_error("Unknown level actor profile");
    return *found;
}
}
