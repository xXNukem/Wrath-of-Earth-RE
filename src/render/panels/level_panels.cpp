#include "render/panels/level_panels.h"
#include <algorithm>
#include <vortex/render/first_person/sprites/sprite_sampling.h>

namespace woe {
namespace {
using namespace vortex;
first_person::FixedSegment endpoints(const PanelInstance &record) {
    constexpr int one = 65536, half = one / 2;
    const int x = record.raw[0] * one, y = record.raw[1] * one;
    if (record.raw[3] & 0x40) {
        if (record.raw[2])
            return {x + one, y, x, y + one};
        return {x, y, x + one, y + one};
    }
    if (record.raw[2])
        return {x + half, y, x + half, y + one};
    return {x, y + half, x + one, y + half};
}

void append_panel(std::size_t index,const PanelInstance &record, const first_person::ProjectedSegment &segment,
                  sprites::IndexedSplit64 split, const LevelAssets &assets, const std::vector<WallHit> &hits,
                  Viewport view, Shading shading, SpriteColumns &out) {
    const auto light = assets.level.attribute(record.raw[0], record.raw[1], 0);
    const auto mode = record.raw[3] & 63;
    // Mode 4 (3FE3h) addresses a full texture every four travel units.
    const auto slot=record.slot() + (mode==4 ? (assets.level.doors.state(index).value_or(0)&31)/4 : 0);
    const auto *texture = mode == 6 ? nullptr : &require_texture(assets.textures, slot);
    for (const auto &col : segment.columns) {
        const auto &wall = hits[col.x];
        if (wall.kind && wall.depth <= col.depth)
            continue;
        auto &dst = out[col.x];
        if (mode == 6) {
            // Fixed-color interleaved rows, initial display phase (GS:16A5A bit 4).
            const double half = view.scale == 1 ? (col.halfHeight >= 81 ? 82 : 2 * (col.halfHeight / 2))
                                                : col.physicalHalfHeight;
            const int first = sprites::coverageEdge(view.horizon() - half, view.height());
            const int past = sprites::coverageEdge(view.horizon() + half, view.height());
            first_person::appendStippledColumn(dst, first, past, view.scale, 1 - (col.x / view.scale & 1),
                                               record.slot() & 255);
            continue;
        }
        if (col.halfHeight >= 0x113)
            continue; // Generated column dispatch limit.
        sprites::IndexedSpriteStyle style;
        if (shading == Shading::original_static)
            if (auto table = assets.shade_tables.wall_table(light, col.halfHeight))
                style.translation = assets.shade_tables.translation(*table);
        sprites::appendSplitIndexedColumn64(texture->indices.data(), col.u, split, style, col.x,
                                            view.horizon(), view.scale, col.halfHeight,
                                            col.physicalHalfHeight + view.scale, dst);
    }
}
} // namespace

const SpriteColumns &LevelPanels::prepare(const LevelAssets &assets, const VisitedCells &visited,
                                          const SpriteBatch &batch, CameraPose pose, ColumnRay forward,
                                          Viewport view, Shading shading, const std::vector<WallHit> &hits,
                                          SpriteScratch &scratch) {
    scratch.wall_depth.resize(hits.size());
    for (std::size_t x = 0; x < hits.size(); ++x)
        scratch.wall_depth[x] = hits[x].kind ? std::uint32_t(hits[x].depth) : UINT32_MAX;
    prepare_sprites(batch.bank, batch.objects, pose, forward, scratch.wall_depth, assets.shade_tables, view,
                    shading == Shading::unshaded, scratch, true);
    const auto spriteView = sprite_projection(pose, forward, view);
    const vortex::first_person::SegmentView projection{int(pose.x), int(pose.y), forward.dx, forward.dy,
                                                       scene_width, view.scale,  176,        0x5b0000,
                                                       -0xba2f,     0xb8ba,      0xba2f};
    order_.clear();
    entities_.clear();
    for (std::size_t i = 0; i < scratch.sprites.size(); ++i) {
        const auto &sprite = scratch.sprites[i];
        if (sprite.placement < batch.cell_count)
            order_.push_back({false, i, sprite.depth, 0});
        else
            entities_.push_back(i);
    }
    std::size_t count = 0;
    const auto &records = assets.level.panels();
    for (std::size_t index = 0; index < records.size(); ++index) {
        const auto &record = records[index];
        const unsigned x = record.raw[0], y = record.raw[1];
        if (x >= 128 || y >= 128 || !visited[y * 128 + x].load(std::memory_order_relaxed))
            continue;
        const auto state = assets.level.doors.state(index);
        if (state.value_or(record.raw[8]) & 0x20)
            continue;
        if (count == panels_.size())
            panels_.emplace_back();
        auto &panel = panels_[count];
        if (!vortex::first_person::projectTexturedSegment(projection, endpoints(record), panel.segment))
            continue;
        panel.index = index;
        panel.split = {};
        if (state && *state && (record.raw[3]&15)!=4) {
            const auto offset = assets.level.doors.displacement(index);
            // The low-U leaf includes the center column (N_NORM:4044h).
            panel.split = {int(offset.x), int(offset.y), true};
        }
        const Node node{true, count++, panel.segment.firstDepth,
                        panel.segment.firstHeight + panel.segment.lastHeight};
        order_.insert(std::find_if(order_.begin(), order_.end(),
                                   [&](const Node &other) {
                                       return other.panel ? node.height < other.height
                                                          : node.depth > other.depth;
                                   }),
                      node);
    }
    // The host inserts type 4 last, in resource order, using first depth even against panels.
    std::sort(entities_.begin(), entities_.end(),
              [&](auto a, auto b) { return scratch.sprites[a].placement < scratch.sprites[b].placement; });
    for (auto i : entities_) {
        const Node node{false, i, scratch.sprites[i].depth, 0};
        order_.insert(std::find_if(order_.begin(), order_.end(),
                                   [&](const Node &other) { return node.depth > other.depth; }),
                      node);
    }
    auto &output = scratch.spans;
    output.columns.resize(view.width());
    for (auto &col : output.columns)
        col.clear();
    useTarget.reset();
    centeredPanels.clear();
    centeredCells.clear();
    contact.reset();
    candidates.clear();
    for (const auto &node : order_) {
        if (node.panel) {
            const auto &panel = panels_[node.index];
            const auto index = panel.index;
            if (panel.segment.crossesCenter && node.depth <= 0x18000) {
                centeredPanels.push_back(index);
                if (assets.level.doors.state(index) == 0u) useTarget = index;
            }
            append_panel(index,records[index], panel.segment, panel.split, assets, hits, view, shading, output.columns);
        } else {
            const auto& sprite = scratch.sprites[node.index];
            const auto cell=batch.objects[sprite.placement].cellIndex;
            if (cell && sprite.depth<=0x18000 && sprite.logicalCenter>=64 && sprite.logicalCenter<=190)
                centeredCells.push_back(*cell);
            const auto friendly = batch.objects[sprite.placement].friendlyContact;
            const auto entity=batch.objects[sprite.placement].entityIndex;
            if (friendly && entity && unsigned(sprite.logicalCenter)<scene_width &&
                (assets.level.instances().entities[*entity].dispatch()&7)<4)
                candidates.push_back({*entity,sprite.logicalCenter,sprite.depth,*friendly});
            if (friendly && sprite.depth > 0x11f9a && unsigned(sprite.logicalCenter) < scene_width)
                contact = HudContact{sprite.logicalCenter, sprite.half_size, *friendly};
            vortex::sprites::appendIndexedSpriteSpans(spriteView, batch.bank, sprite, output);
        }
    }
    return output.columns;
}
} // namespace woe
