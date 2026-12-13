#include "resources/item_catalog.h"
#include "resources/dos_data.h"
#include "resources/rsc_archive.h"
#include "resources/hud_bank.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace woe {
namespace {
constexpr unsigned sprites = 0xe499, descriptors = 0xe5cd, names = 0xe79b;
constexpr unsigned namesEnd = names + 0x3da; // Range copied by N_SETUP:F58Ch.
}

const Sprite& ItemDescriptor::sprite(const HudBank& bank, unsigned phase) const {
    if (phase >= frameCount) throw std::out_of_range("Invalid item sprite phase");
    return bank.sprites.at(spriteBase + phase);
}

std::vector<std::uint8_t> ItemCatalog::pickup_text(unsigned id) const {
    std::vector<std::uint8_t> text(pickupPrefix.begin(), pickupPrefix.end());
    const auto& name = items.at(id).name;
    text.insert(text.end(), name.begin(), name.end());
    return text;
}

ItemCatalog ItemCatalog::load(RscArchive& archive, const std::filesystem::path& exe) {
    std::ifstream file(exe, std::ios::binary);
    file.seekg(dos_data::fs_base + 0x52b9);
    std::array<std::uint8_t, 2 * iconCount> icons;
    if (!file.read(reinterpret_cast<char*>(icons.data()), icons.size()))
        throw std::runtime_error("Incomplete inventory icon table");
    auto catalog = decode(archive.read("N_SETUP.DRV", 0, namesEnd), icons);
    const auto message = [&](unsigned offset) {
        file.seekg(dos_data::fs_base + offset);
        std::vector<std::uint8_t> text;
        for (int glyph; (glyph=file.get()) != 255;) {
            if (!dos_data::text_code(glyph) || text.size() >= 128)
                throw std::runtime_error("Invalid ECM message");
            text.push_back(static_cast<std::uint8_t>(glyph));
        }
        return text;
    };
    catalog.mineArmed = message(0x4c5e);
    catalog.launcherArmed = message(0x4c45);
    catalog.ecmReady = message(0x4c37);
    catalog.ecmLow = message(0x4c09);
    catalog.ecmDrained = message(0x80);
    catalog.ecmDestroyed = message(0x5792);
    return catalog;
}

ItemCatalog ItemCatalog::decode(const std::vector<std::uint8_t>& setup,
                                const std::array<std::uint8_t, 2 * iconCount>& icons) {
    if (setup.size() < namesEnd) throw std::runtime_error("Incomplete item descriptors or names");
    ItemCatalog result{};
    for (unsigned id = 0; id < count; ++id) {
        const auto record = descriptors + 6 * id;
        const auto image = sprites + 4 * id;
        auto& item = result.items[id];
        item.nameOffset = dos_data::word(setup, record);
        if (item.nameOffset < names || item.nameOffset >= namesEnd)
            throw std::runtime_error("Invalid item name offset");
        const auto begin = setup.begin() + item.nameOffset;
        const auto end = std::find(begin, setup.begin() + namesEnd, 0xff);
        if (end == setup.begin() + namesEnd || !std::all_of(begin, end, dos_data::text_code))
            throw std::runtime_error("Invalid item name");
        item.name.assign(begin, end);
        item.effect = setup[record + 2];
        item.magnitude = setup[record + 3];
        if (setup[record + 4] > 1 || setup[record + 5] > 1) throw std::runtime_error("Invalid item flags");
        item.admitted = setup[record + 4] != 0;
        item.automatic = setup[record + 5] != 0;
        item.spriteBase = dos_data::word(setup, image);
        item.initialPhase = setup[image + 2];
        item.frameCount = setup[image + 3];
        if (item.initialPhase >= item.frameCount ||
            item.spriteBase + item.frameCount > HudBank::original_sprite_count)
            throw std::runtime_error("Invalid shared item sprite range");
        if (id < iconCount) {
            const unsigned selector = dos_data::word(icons, 2 * id);
            if (selector % 4 || selector / 4 >= HudBank::piece_count)
                throw std::runtime_error("Invalid inventory icon selector");
            item.iconPiece = selector / 4;
        }
    }
    const unsigned name = result.items.front().nameOffset;
    if (name < names + result.pickupPrefix.size()) throw std::runtime_error("Missing pickup message prefix");
    std::copy_n(setup.begin()+name-result.pickupPrefix.size(), result.pickupPrefix.size(), result.pickupPrefix.begin());
    return result;
}
}
