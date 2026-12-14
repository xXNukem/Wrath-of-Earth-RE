#include "test_check.h"
#include "reference_digest.h"
#include "player/inventory.h"
#include "resources/rsc_archive.h"
#include "resources/hud_bank.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
using namespace woe;
using woe_test::expect_rejection;
using woe_test::require;

void slots() {
    Inventory inventory;
    require(inventory.selected() == 0 && std::all_of(inventory.slots().begin(), inventory.slots().end(),
            [](auto id) { return id == Inventory::empty; }), "Initial slots");
    inventory.previous();
    require(inventory.selected() == 9, "Selection wrap backward");
    inventory.next();
    require(inventory.selected() == 0, "Selection wrap forward");
    inventory.select(5);
    for (unsigned i = 0; i < Inventory::capacity; ++i)
        require(inventory.insert(13) && inventory.slots()[i] == 13, "First free slot or duplicate");
    const auto full = inventory.slots();
    require(!inventory.insert(8) && inventory.slots() == full, "Full inventory");
    inventory.clear(7);
    inventory.clear(2);
    require(inventory.insert(8) && inventory.slots()[2] == 8 && inventory.slots()[7] == Inventory::empty,
            "Lowest free slot");
    const auto before = inventory.slots();
    expect_rejection<std::out_of_range>([&] { inventory.insert(77); }, "Inserted item 77");
    expect_rejection<std::out_of_range>(
        [&] { inventory.insert(Inventory::empty); }, "Inserted the empty sentinel");
    expect_rejection<std::out_of_range>([&] { inventory.select(10); }, "Selected slot 10");
    expect_rejection<std::out_of_range>([&] { inventory.clear(10); }, "Cleared slot 10");
    require(inventory.slots() == before && inventory.selected() == 5, "Mutation after rejection");
}

void catalog(const std::filesystem::path& directory) {
    RscArchive archive(directory / "WOE.RSC");
    const auto items = ItemCatalog::load(archive, directory / "WOE.EXE");
    const auto bank = HudBank::load(archive);
    // FNV-1a over the DOS records in ID order, names through FF, sprite and host icon selectors.
    woe_test::Digest hash;
    for (const auto& item : items.items) {
        hash.word(item.nameOffset);
        hash.byte(item.effect); hash.byte(item.magnitude); hash.byte(item.admitted); hash.byte(item.automatic);
        hash.bytes(item.name);
        hash.byte(0xff);
        hash.word(item.spriteBase); hash.byte(item.initialPhase); hash.byte(item.frameCount);
        for (unsigned phase = 0; phase < item.frameCount; ++phase)
            require(&item.sprite(bank, phase) == &bank.sprites.at(item.spriteBase + phase), "Sprite reference");
        if (item.iconPiece) {
            require(*item.iconPiece < bank.pieces.size(), "999 icon reference");
            hash.word(*item.iconPiece * 4);
        }
    }
    require(hash.value == 0x5e678fa38aae972cull, "Descriptor, name or graphic selector differs from DOS");
    require(items.items.at(8).iconPiece == 39 && !items.items.at(56).iconPiece, "Host icon directory extent");
    expect_rejection<std::out_of_range>(
        [&] { items.items[8].sprite(bank, 1); }, "Accepted an extra animation phase");

    const auto setup = archive.read("N_SETUP.DRV");
    std::array<std::uint8_t, 2 * ItemCatalog::iconCount> icons{};
    const auto invalid = [&](unsigned offset, unsigned value) {
        auto malformed = setup;
        malformed.at(offset) = value;
        expect_rejection<std::runtime_error>(
            [&] { ItemCatalog::decode(malformed, icons); }, "Accepted a malformed item descriptor");
    };
    invalid(0xe5ce, 0);    // Name outside the relocated string block.
    invalid(0xe7ad, 200);  // Undefined glyph.
    invalid(0xe5d1, 2);    // Invalid admission flag.
    invalid(0xe49a, 255);  // Sprite range outside 999.
    invalid(0xe49b, 5);    // Phase equals frame count.
    auto malformed = setup;
    std::fill(malformed.begin()+0xe79b, malformed.begin()+0xeb75, 0);
    expect_rejection<std::runtime_error>(
        [&] { ItemCatalog::decode(malformed, icons); }, "Accepted an unterminated item name");
    malformed.resize(0xe79b);
    expect_rejection<std::runtime_error>(
        [&] { ItemCatalog::decode(malformed, icons); }, "Accepted a truncated name table");
    icons[0] = 1;
    expect_rejection<std::runtime_error>(
        [&] { ItemCatalog::decode(setup, icons); }, "Accepted an unaligned icon offset");
    icons[1] = 2;
    icons[0] = 0;
    expect_rejection<std::runtime_error>(
        [&] { ItemCatalog::decode(setup, icons); }, "Accepted an out-of-bank icon");
}
}

int main(int argc, char** argv) try {
    slots();
    if (argc == 2) catalog(argv[1]);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
