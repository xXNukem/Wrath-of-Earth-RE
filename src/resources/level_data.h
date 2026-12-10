#pragma once

#include "resources/instances.h"
#include "world/camera_pose.h"
#include "resources/sprites.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
class RscArchive;

struct MapLegend {
    using Text = std::vector<std::uint8_t>;
    struct Place { unsigned x,y; Text name; };
    Text title;
    std::vector<Place> places;
};

class LevelData {
public:
    static constexpr unsigned level_count = 12;
    unsigned number() const { return number_; }
    static LevelData load(RscArchive& archive, unsigned number, std::uint64_t library_size);
    std::uint8_t attribute(unsigned x, unsigned y, unsigned plane) const;
    std::optional<std::uint32_t> library_offset(unsigned slot) const;
    unsigned primary_material(int kind, unsigned appearance, unsigned side_word) const;
    unsigned secondary_material(unsigned appearance, unsigned side_word) const;
    std::vector<Sprite> sprites() const;
    const LevelInstances& instances() const { return instances_; }
    const EntitySpriteInstance& actor(unsigned ordinal) const { return instances_.entities.at(ordinal); }
    std::vector<std::uint8_t> script_stream() const;
    MapLegend map_legend() const;
    CameraPose start_pose() const;
    std::vector<std::uint8_t> panorama_stream() const;
    const auto& decoded() const { return decoded_; }
    const auto& resource() const { return resource_; }

protected:
    std::uint8_t& attribute_byte(unsigned x,unsigned y,unsigned plane);
    std::uint8_t& face_material_byte(unsigned appearance,unsigned side,unsigned byte);
    LevelInstances instances_;
private:
    LevelData() = default;
    unsigned number_{};
    std::size_t first_end_ = 0;
    std::vector<std::uint8_t> resource_;
    std::vector<std::uint8_t> decoded_;
};
}
