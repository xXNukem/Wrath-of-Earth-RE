#include "resources/projectile_catalog.h"
#include "resources/dos_data.h"
#include "resources/hud_bank.h"
#include "resources/item_catalog.h"

#include <array>
#include <cstdint>
#include <stdexcept>

namespace woe {
ProjectileCatalog read_projectile_catalog(std::istream& executable) {
    ProjectileCatalog definitions{};
    auto read=[&](unsigned address,auto& bytes) {
        executable.seekg(dos_data::fs_base + address);
        if (!executable.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))
            throw std::runtime_error("Incomplete projectile catalog");
    };
    std::array<std::uint8_t,21> types;
    std::array<std::uint8_t,42> lives;
    constexpr unsigned first=0x38;
    std::array<std::uint8_t,21> guidance,impact,count;
    std::array<std::int8_t,21> powers;
    std::array<std::uint8_t,42> sounds;
    read(0x57d7 + first*2, sounds);
    read(0x1ef9,powers);
    read(0x1eba,types);
    read(0x1ecf,lives);
    read(0x577b+first,guidance);
    read(0x57e5+first,impact);
    read(0x57fa+first,count);
    for (unsigned i=0;i<definitions.size();++i) {
        const unsigned type=types[i]&127;
        if (type<first || type>=ItemCatalog::count)
            throw std::runtime_error("Invalid projectile type");
        const auto j=type-first;
        if (!count[j] || impact[j]+count[j]>HudBank::original_sprite_count || guidance[j]>1)
            throw std::runtime_error("Invalid projectile descriptor");
        definitions[i]={types[i],dos_data::word(lives, 2 * i),
                        impact[j],count[j],guidance[j]==1,dos_data::word(sounds, 2*j),powers[j]};
    }
    return definitions;
}
}
