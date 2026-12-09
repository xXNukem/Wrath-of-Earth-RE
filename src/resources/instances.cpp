#include "resources/instances.h"
#include "resources/item_catalog.h"

#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
constexpr std::size_t directory = 0x29c00;
constexpr std::size_t payload = directory + 24;
constexpr std::size_t payload_size = 0x7800;

std::uint32_t dword(const std::uint8_t* p) {
    return p[0] | (std::uint32_t{p[1]} << 8) | (std::uint32_t{p[2]} << 16)
                | (std::uint32_t{p[3]} << 24);
}

std::int32_t coordinate(const std::uint8_t* p) {
    const auto value = dword(p);
    return value <= INT32_MAX ? static_cast<std::int32_t>(value)
                              : -1 - static_cast<std::int32_t>(UINT32_MAX - value);
}

template<class Record>
std::vector<Record> read_list(const std::vector<std::uint8_t>& decoded, unsigned slot) {
    const auto* descriptor = decoded.data() + directory + slot * 6;
    const auto start = dword(descriptor);

    const unsigned count = descriptor[4] | (descriptor[5] << 8);
    constexpr auto stride = std::tuple_size<decltype(Record::raw)>::value;
    const auto length = count * stride;
    // The fourth descriptor has no successor. Unused payload follows its live records.
    if (start > payload_size || length > payload_size - start ||
        (slot < 3 && start + length != dword(descriptor + 6)))
        throw std::runtime_error("Invalid level instance list bounds");

    std::vector<Record> records(count);
    auto cursor = decoded.begin() + payload + start;
    for (auto& record : records) {
        std::copy_n(cursor, stride, record.raw.begin());
        cursor += stride;
    }
    return records;
}
}

std::int32_t EntitySpriteInstance::x() const { return coordinate(raw.data()); }
std::int32_t EntitySpriteInstance::y() const { return coordinate(raw.data() + 4); }

LevelInstances decode_instances(const std::vector<std::uint8_t>& decoded) {
    if (decoded.size() < payload + payload_size)
        throw std::runtime_error("Truncated level instance block");
    LevelInstances result{read_list<PanelInstance>(decoded, 0), read_list<CellSpriteInstance>(decoded, 2),
                          read_list<EntitySpriteInstance>(decoded, 1), read_list<GroundObject>(decoded, 3)};
    for (const auto& object : result.ground) {
        if (object.id() >= ItemCatalog::count || object.raw[1] >= 128 || object.raw[2] >= 128)
            throw std::runtime_error("Invalid ground object ID or cell");
    }
    return result;
}
}
