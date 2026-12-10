#include "world/level.h"
#include "resources/rsc_archive.h"

#include <filesystem>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Records>
std::uint64_t fingerprint(const Records& records) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const auto& record : records)
        for (auto byte : record.raw)
            hash = (hash ^ byte) * 1099511628211ull;
    return hash;
}

void expect_invalid(const std::vector<std::uint8_t>& bytes) {
    try {
        woe::decode_instances(bytes);
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error("Accepted malformed instance list");
}
}

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    woe::RscArchive archive(argv[1]);
    const auto level = woe::Level::load(archive, 0, std::filesystem::file_size(argv[2]));
    const auto instances = level.instances();
    require(instances.panels.size()==225 && instances.panels.at(0x3ba/9).slot()==0x95 &&
            instances.panels.at(0x3a8/9).slot()==0x19, "Panel descriptors");
    const auto bank = level.sprites();
    require(instances.cells.size() == 721 && instances.entities.size() == 278, "List counts");
    require(fingerprint(instances.entities) == 0x9bdf06a540a3a065ull, "Type 4 record contents");
    require(fingerprint(instances.cells) == 0x62278bf7db99e12full, "Type 1 record contents");
    for (const auto& cell : instances.cells) {
        require(cell.node_type == 1 && cell.image() < bank.size(), "Cell image");
        require(cell.x() == (cell.raw[0] << 16) + 0x8000 &&
                cell.y() == (cell.raw[1] << 16) + 0x8000, "Cell centre");
    }
    for (const auto& entity : instances.entities)
        require(entity.node_type == 4 && entity.base() < bank.size(), "Entity base");

    constexpr std::array<std::uint64_t,12> floorHashes{
        0x4dde2313c00b3e8full, 0x6b886325d3259e09ull, 0xb4273569c1cdad1aull, 0x6602d1ccf24e620bull,
        0xf0b6ad7f13105370ull, 0xaae06928bb5ab57eull, 0x6e768f65b3280ffaull, 0x6de76e0f7590ad39ull,
        0xd2286ea69d3d499bull, 0xee0dc900468e48eeull, 0x743a518d2352c9f6ull, 0x31019f71a7fea261ull};
    for (unsigned i = 0; i < floorHashes.size(); ++i) {
        const auto data = woe::LevelData::load(archive, i, std::filesystem::file_size(argv[2]));
        require(fingerprint(data.instances().ground) == floorHashes[i], "Original floor records");
    }
    const auto& first = level.ground_objects().front();
    require(first.id() == 4 && first.x() == 0x2b8000 && first.y() == 0x1f8000, "Ground placement");

    unsigned occupied = 0;
    for (unsigned y = 0; y < 128; ++y)
        for (unsigned x = 0; x < 128; ++x)
            occupied += level.occupied((x << 16) + 0x8000, (y << 16) + 0x8000);
    require(occupied == 278, "Occupied level-000 centres");
    for (const auto& entity : instances.entities)
        require(level.occupied(entity.x(), entity.y()), "Registered level-000 entity");

    struct Reference {
        unsigned ordinal, x_cell, y_cell, base, stored_facing, live_facing, image;
    };
    constexpr Reference references[] = {
        {46,81,16,232,0,4,246}, {47,77,16,232,0,5,245},
        {4,74,13,0,4,5,13}, {5,86,13,0,4,3,15}
    };
    for (const auto& ref : references) {
        const auto& entity = instances.entities.at(ref.ordinal);
        require(entity.x() == (ref.x_cell << 16) + 0x8000 &&
                entity.y() == (ref.y_cell << 16) + 0x8000, "Stored DOS placement");
        require(entity.base() == ref.base && entity.orientation() == ref.stored_facing,
                "Stored DOS image fields");
        // IM-016B sample.gs: selector 328Dh at heading 0400h, using live facing.
        auto live=entity;
        live.raw[0x0f]=2;
        live.raw[0x12]=static_cast<std::uint8_t>(ref.live_facing);
        const auto frames=live.current_frames();
        require(frames.directional && frames.first + 8*live.group() + ((2u-live.orientation())&7)==ref.image,
                "DOS draw reference");
    }

    auto damaged = level.decoded();
    damaged[0x29c04] ^= 1;
    expect_invalid(damaged);
    damaged=level.decoded();
    damaged[0x29c10] ^= 1; // Type 1 count disagrees with the following descriptor.
    expect_invalid(damaged);
    damaged = level.decoded();
    damaged[0x29c09] = 0xff; // Type 4 offset exceeds its block.
    expect_invalid(damaged);
    damaged = level.decoded();
    damaged[0x29c17] = 255; // Last list exceeds the payload, which has no following descriptor.
    expect_invalid(damaged);
    const auto floor = 0x29c18 + 0x408c; // First level-000 floor record.
    for (unsigned field = 0; field < 3; ++field) {
        damaged = level.decoded();
        damaged.at(floor + field) = field == 0 ? 77 : 128;
        expect_invalid(damaged);
    }
    damaged.resize(0x31417);
    expect_invalid(damaged);
}
