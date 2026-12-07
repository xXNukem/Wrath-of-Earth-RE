#include "game/sprite_preparation.h"

#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
std::int64_t high_word(std::int64_t value) {
    return value / 65536 - (value % 65536 < 0);
}

void prepare_columns(PreparedSprite& sprite, int center,
                     const std::array<std::uint32_t, scene_width>& primary) {
    const int k = sprite.half_size;
    int source = 0;
    int error = k >= 32 ? 62 - k : 2 * k - 31;
    auto append = [&](int x, int u) {
        if (x >= 0 && x < scene_width && sprite.depth < primary[x])
            sprite.columns.push_back({x, u});
    };
    for (int step = 0; step < k; ++step) {
        append(center - step, 31 - source);
        append(center + 1 + step, 32 + source);
        // Paired source cursors, N_NORM 2A97–2BC7. Enlarged sprites
        // repeat pairs, reduced sprites skip pairs between destination writes.
        if (k >= 32) {
            if (error >= 0) {
                ++source;
                error -= 2 * k;
            }
            error += 62;
        } else {
            ++source;
            while (error < 0) {
                ++source;
                error += 2 * k;
            }
            error += 2 * k - 62;
        }
    }
}
}

std::optional<std::uint8_t> PreparedSprite::output_index(const ShadeTables& shades,
    std::uint8_t source, int x, int y, bool unshaded) const {
    if (!source) return {};
    const auto index = unshaded ? source : shades.translate(shade_table, source);
    if (!alternate) return index;
    if (!index || ((x ^ y) & 1) == 0) return {};
    return 0xff;
}

std::vector<PreparedSprite> prepare_sprites(const vortex::sprites::Bank& bank,
    const std::vector<WorldSprite>& sprites, const CameraPose& pose, const ColumnRay& forward,
    const std::array<std::uint32_t, scene_width>& primary_depth, const ShadeTables& shades) {
    std::vector<PreparedSprite> result;
    for (const auto& sprite : sprites) {
        const auto dx = std::int64_t(sprite.x) - pose.x;
        const auto dy = std::int64_t(sprite.y) - pose.y;
        const auto depth = high_word(dx * forward.dx) + high_word(dy * forward.dy);
        if (depth < 0x54b6) continue;
        const int k = int(0x5b0000 / depth);
        if (!k) continue;
        const auto lateral = high_word(dx * forward.dy) - high_word(dy * forward.dx);
        const auto q = lateral * 0xb00000 / depth;
        const auto word = static_cast<std::uint16_t>(128 + high_word(q));
        const int center = word < 32768 ? int(word) : int(word) - 65536;
        unsigned offset = sprite.group;
        if (sprite.orientation) {
            const unsigned sector = ((unsigned(pose.heading) + 256) / 512 - *sprite.orientation) & 7;
            offset = (8 * offset + sector) & 255;
        }
        const std::size_t image_index = sprite.base + offset;
        const vortex::sprites::Image& image = bank.images.at(image_index);
        if (image.texture.width != 64 || image.texture.height != 64 || image.indices.size() != 4096)
            throw std::invalid_argument("Expected a decoded 64x64 indexed sprite");
        auto table = shades.wall_table(sprite.light, k);
        if (!table) table = sprite.live_table;
        if (!table || *table >= 32) throw std::invalid_argument("Unresolved sprite shade table");
        const int horizon = scene_height / 2;
        const int visible = std::min(k + 1, horizon);
        PreparedSprite prepared{image_index, std::uint32_t(depth), k, horizon - visible,
                                horizon + visible, *table, sprite.alternate, {}};
        prepare_columns(prepared, center, primary_depth);
        if (!prepared.columns.empty()) result.push_back(std::move(prepared));
    }
    std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.depth > b.depth;
    });
    return result;
}
}
