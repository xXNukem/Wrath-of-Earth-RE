#include "resources/combat_lighting.h"
#include "resources/rsc_archive.h"
#include "resources/game_random.h"
#include <algorithm>
#include <fstream>
#include <numeric>
#include <stdexcept>

namespace woe {
CombatLighting::CombatLighting(const std::filesystem::path& directory) {
    RscArchive archive(directory/"WOE.RSC");
    const auto remap=archive.read("N_NORM.DRV",0x250,remap_.size());
    if (remap.size()!=remap_.size()) throw std::runtime_error("Incomplete projectile lighting tables");
    std::copy(remap.begin(),remap.end(),remap_.begin());
    std::iota(rows_.begin(),rows_.end(),16);
    std::ifstream exe(directory/"WOE.EXE",std::ios::binary);
    constexpr unsigned first=0x1f96,second=0x20e4,end=0x22fa;
    std::array<std::uint8_t,end-first> bytes;
    exe.seekg(0xf9c0+first);
    if (!exe.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
        throw std::runtime_error("Incomplete lighting programs");
    unsigned pos=0;
    const auto word=[&](unsigned i){return bytes.at(i)|(unsigned(bytes.at(i+1))<<8);};
    for (unsigned i=0;i<programs_.size();++i) {
        auto& p=programs_[i];
        const unsigned count=bytes.at(pos+1);
        p.mode=bytes.at(pos); p.phase=bytes.at(pos+2);
        p.period=word(pos+3); p.remaining=word(pos+5);
        if (!count || p.phase>=count || (p.mode!=0 && p.mode!=2 && p.mode!=4))
            throw std::runtime_error("Invalid lighting program");
        pos+=7;
        for (unsigned j=0;j<count;++j,pos+=4) {
            const auto v=word(pos)|(std::uint32_t(word(pos+2))<<16);
            if (i<12 ? ((v&255) || v>=0x2000) : (v&0xffc0c0c0))
                throw std::runtime_error("Invalid lighting program frame");
            p.frames.push_back(v);
        }
        if (i==11 || i==23) {
            if (word(pos)!=0xffff || first+pos+2!=(i==11 ? second : end))
                throw std::runtime_error("Invalid lighting program boundary");
            pos+=2;
        }
    }
}

std::uint8_t CombatLighting::selector(std::uint8_t light) const {
    return light>=32 && light<48 ? rows_[light-32] : light;
}

void CombatLighting::advance(std::uint16_t ticks,GameRandom& random) {
    unsigned dac=0; // 2C9Ah resets the VGA write address before the second list.
    for (unsigned i=0;i<programs_.size();++i) {
        auto& p=programs_[i];
        p.remaining-=ticks;
        if (!(p.remaining&0x8000)) continue;
        p.remaining=p.mode==0 ? random.next()&p.period : p.period;
        p.phase=p.mode==4 ? random.next()&(p.frames.size()-1) : (p.phase+1)%p.frames.size();
        const auto frame=p.frames[p.phase];
        if (i<12) rows_[i]=frame>>8;
        else {
            colors_[dac++]={std::uint8_t(frame),std::uint8_t(frame>>8),std::uint8_t(frame>>16)};
            hasColors_=true;
        }
    }
}
}
