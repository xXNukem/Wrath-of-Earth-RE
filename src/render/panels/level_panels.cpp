#include "render/panels/level_panels.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace woe {
namespace {
constexpr int use_depth = 0x18000; // One and a half cells in 16.16.


vortex::sprites::IndexedPanelMaterial material(std::size_t index,const PanelInstance& record,
                                                const LevelAssets& assets) {
    const auto mode=record.raw[3]&63;
    // Fixed-color interleaved rows, initial display phase (GS:16A5A bit 4).
    if (mode==6)
        return {nullptr,vortex::sprites::PanelStipple{std::uint8_t(record.slot()),true,true}};
    // Mode 4 (3FE3h) addresses a full texture every four travel units.
    const auto slot=record.slot() + (mode==4 ? (assets.level.doors.state(index).value_or(0)&31)/4 : 0);
    return {require_texture(assets.textures,slot).indices.data(),{},0x113,0,
            std::pair{int(record.raw[0]),int(record.raw[1])}};
}
} // namespace

const SpriteColumns &LevelPanels::prepare(const LevelAssets &assets, const VisitedCells &visited,
                                          const SpriteBatch &batch,CameraPose pose,
                                          const vortex::sprites::GridObjectView& view,SpriteScratch &scratch) {
    const auto& records=assets.level.panels();
    useTarget.reset();
    centeredPanels.clear();
    centeredCells.clear();
    contact.reset();
    candidates.clear();
    const vortex::sprites::IndexedPanelBatch panels{-0xba2f,0xb8ba,0xba2f,records.size(),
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
                if (assets.level.doors.state(index)==0u) useTarget=index;
            }
            return material(index,records[index],assets);
        },batch.cell_count,[](const auto& item,const auto& other) {
            return item.panel && other.panel ? item.height<other.height : item.depth>other.depth;
        },[&](const auto& sprite) {
            const auto& object = batch.objects[sprite.placement];
            const int center = sprite.logicalCenter;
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
    return scratch.prepare(view,actor_batch(batch.bank,batch.objects,pose),&panels);
}
} // namespace woe
