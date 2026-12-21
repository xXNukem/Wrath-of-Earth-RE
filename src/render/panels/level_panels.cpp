#include "render/panels/level_panels.h"

#include <vortex/core/animation.h>
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstdint>
#include <optional>
#include <utility>

namespace woe {
std::optional<unsigned> panel_slot(const LevelAssets& assets, std::size_t index) {
    const auto& record = assets.level.panels().at(index);
    const auto mode = record.raw[3] & 63;
    if (mode == 6) return {};
    // Mode 4 (3FE3h) addresses a full texture every four travel units.
    return record.slot() + (mode == 4 ? vortex::animation::tickFrame(assets.level.doors.state(index).value_or(0) & 31,8,4) : 0);
}

namespace {
constexpr int use_depth = 0x18000; // One and a half cells in 16.16.


vortex::sprites::IndexedPanelMaterial material(std::size_t index,const PanelInstance& record,
                                                const LevelAssets& assets) {
    const auto slot = panel_slot(assets, index);
    // Fixed-color interleaved rows, initial display phase (GS:16A5A bit 4).
    if (!slot)
        return {nullptr,vortex::sprites::PanelStipple{std::uint8_t(record.slot()),true,true}};
    return {require_texture(assets.textures, *slot).indices.data(),
            {},
            0x113,
            0,
            std::pair{int(record.raw[0]), int(record.raw[1])},
            {},
            assets.textures[*slot]->mask()};
}
} // namespace

const SpriteColumns &LevelPanels::prepare(const LevelAssets &assets, const VisitedCells &visited,
                                          const SpriteBatch &batch,CameraPose pose,
                                          const vortex::sprites::GridObjectView& view,SpriteScratch &scratch) {
    const auto& records=assets.level.panels();
    useTarget.reset();
    visiblePanels.clear();
    visibleDoor.reset();
    std::int64_t doorDepth = use_depth + 1;
    speaker.reset();
    std::pair<int, int> bestSpeaker{scene_width, 0};
    centeredPanels.clear();
    centeredCells.clear();
    contact.reset();
    candidates.clear();
    const auto& camera=view.camera;
    const bool native=camera.logicalWidth==scene_width && camera.focalPixels==scene_focal_pixels;
    const auto slope=[&](int column) { return int(std::int64_t(column)*65536/camera.focalPixels); };
    const int left=native ? 0xba2f : slope(camera.logicalWidth/2);
    const int right=native ? 0xb8ba : slope(camera.logicalWidth/2-1);
    const vortex::sprites::IndexedPanelBatch panels{-left,right,left,records.size(),
        [&](std::size_t index)->std::optional<vortex::sprites::IndexedPanel> {
            const auto& record=records[index];
            const unsigned x=record.raw[0],y=record.raw[1];
            if (x>=128 || y>=128 || !visited[y*128+x].load(std::memory_order_relaxed)) return {};
            if (auto panel=vortex::sprites::openingPanel(assets.level.doors.openings(),index,true))
                return panel;
            if (record.raw[8]&0x20) return {}; // Script-disabled passive panel.
            return vortex::sprites::IndexedPanel{vortex::sprites::panelFrame(panel_cell(record))};
        },[&](auto index,const auto& segment) {
            if (segment.crossesCenter && segment.firstDepth <= use_depth) {
                centeredPanels.push_back(index);
                const bool closed = assets.level.doors.state(index) == 0u;
                if (closed) useTarget = index;
                // The material callback runs before primary wall clipping.
                // Contextual use needs at least one unobstructed projected column.
                const auto visible = [&](const auto& column) {
                    const auto& hit = view.hits.at(column.x);
                    return !hit.kind || column.depth < hit.depth;
                };
                if (std::any_of(segment.columns.begin(),segment.columns.end(),visible)) {
                    visiblePanels.push_back(index);
                    if (closed && segment.firstDepth < doorDepth) {
                        visibleDoor = index;
                        doorDepth = segment.firstDepth;
                    }
                }
            }
            return material(index,records[index],assets);
        },batch.cell_count,[](const auto& item,const auto& other) {
            return item.panel && other.panel ? item.height<other.height : item.depth>other.depth;
        },[&](const auto& sprite) {
            const auto& object = batch.objects[sprite.placement];
            const int center = sprite.logicalCenter;
            if (object.entityIndex && center >= 64 && center <= 190 && !sprite.columns.empty() &&
                assets.level.can_talk(*object.entityIndex, pose)) {
                const auto score = std::make_pair(std::abs(center - scene_width / 2), int(sprite.depth));
                if (score < bestSpeaker) {
                    speaker = *object.entityIndex;
                    bestSpeaker = score;
                }
            }
            if (object.cellIndex && sprite.depth <= use_depth && center >= 64 && center <= 190)
                centeredCells.push_back(*object.cellIndex);

            if (!object.friendlyContact || center < 0 || center >= scene_width) return;
            const bool friendly = *object.friendlyContact;
            if (object.entityIndex)
                candidates.push_back({*object.entityIndex, center, sprite.depth, friendly});
            // Only the last eligible contact in draw order reaches the HUD.
            if (sprite.depth > SightCandidate::depth_threshold)
                contact = HudContact{center, sprite.half_size, friendly};
        }};
    const auto& columns = scratch.prepare(view,actor_batch(batch.bank,batch.objects,pose),&panels);
    if (visibleDoor && bestSpeaker.second >= doorDepth) speaker.reset();
    return columns;
}
} // namespace woe
