#include "resources/weapon_catalog.h"
#include "resources/dos_data.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace woe {
namespace {
using Tables = std::array<std::uint8_t,0x5839>;

// The F3 catalog has its own bounds within the executable's FS data segment.
std::string label(const Tables& fs,unsigned& address,unsigned end,std::vector<std::uint8_t>& glyphs) {
    std::string result;
    while (address<end) {
        const auto glyph=fs.at(address++);
        if (glyph==255) return result;
        glyphs.push_back(glyph);
        if (glyph<26) result+=char('A'+glyph);
        else if (glyph<36) result+=char('0'+glyph-26);
        else if (glyph==253) result+=' ';
        else if (glyph==40) result+='-';
        else throw std::runtime_error("Invalid F3 weapon glyph");
    }
    throw std::runtime_error("Unterminated F3 weapon text");
}

unsigned number(const std::string& text) {
    unsigned value{};
    const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);
    if (parsed.ec!=std::errc{} || text.find_first_not_of(' ',parsed.ptr-text.data())!=std::string::npos)
        throw std::runtime_error("Invalid F3 weapon number");
    return value;
}

WeaponSupply supply(unsigned address) {
    switch (address) {
    case 0xa61e: return WeaponSupply::battery;
    case 0xa620: return WeaponSupply::plasma;
    case 0xa622: return WeaponSupply::rockets;
    case 0xa624: return WeaponSupply::homing;
    default: throw std::runtime_error("Unknown DOS weapon supply");
    }
}

WeaponGuidance guidance(const std::string& text) {
    if (text=="NONE") return WeaponGuidance::none;
    if (text=="TRACK") return WeaponGuidance::trackingSight;
    if (text=="HOMING") return WeaponGuidance::homing;
    throw std::runtime_error("Unknown F3 weapon guidance");
}
}

WeaponCatalog load_weapon_catalog(const std::filesystem::path& executable) {
    std::ifstream file(executable,std::ios::binary);
    Tables fs;
    file.seekg(dos_data::fs_base);
    if (!file.read(reinterpret_cast<char*>(fs.data()),fs.size()))
        throw std::runtime_error("Incomplete WOE.EXE weapon tables");
    const auto shots=read_projectile_catalog(file);
    WeaponCatalog catalog{};
    for (unsigned id=0;id<catalog.size();++id) {
        auto& weapon=catalog[id];
        unsigned name=dos_data::word(fs, 0x50fa+2*id), stats=dos_data::word(fs, 0x51dc+2*id);
        if (name<0x5108 || stats<0x51ea) throw std::runtime_error("Invalid F3 weapon directory");
        weapon.name=label(fs,name,0x51a4,weapon.nameGlyphs);
        weapon.range=number(label(fs,stats,0x5294,weapon.fieldGlyphs[0]));
        weapon.guidance=guidance(label(fs,stats,0x5294,weapon.fieldGlyphs[1]));
        const auto displayed=number(label(fs,stats,0x5294,weapon.fieldGlyphs[2]));
        weapon.ammunitionLabel=label(fs,stats,0x5294,weapon.fieldGlyphs[3]);
        weapon.relativePower=number(label(fs,stats,0x5294,weapon.fieldGlyphs[4]));
        weapon.reloadTicks=dos_data::word(fs, 0x1f0e + 2*id);
        if (weapon.reloadTicks!=4ull*displayed) throw std::runtime_error("Inconsistent F3 reload time");
        weapon.cost=dos_data::word(fs, 0x1f32+2*id);
        static_cast<ProjectileDefinition&>(weapon)=shots[id];
        weapon.sightSelector=fs[0x5294+id];
        const auto pointer=0x1f18+4*id;
        weapon.supply=id==0 ? WeaponSupply::unlimited : supply(dos_data::dword(fs, pointer));
    }
    return catalog;
}
}
