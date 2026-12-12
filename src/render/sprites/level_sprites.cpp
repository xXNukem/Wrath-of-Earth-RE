#include <vortex/core/geometry/neighborhood.h>
#include <vortex/core/frame_sequence.h>
#include "render/sprites/level_sprites.h"
#include "world/level.h"
#include "resources/item_catalog.h"

namespace woe {
LevelSprites::LevelSprites(const Level& level, const std::vector<Sprite>& common) {
    const auto append=[&](const Sprite& pixels) {
        auto& image = bank_.images.emplace_back();
        image.texture.width = image.texture.height = 64;
        image.indices.assign(pixels.begin(), pixels.end());
    };
    for (const auto& pixels : level.sprites()) append(pixels);
    commonBase_=bank_.images.size();
    for (const auto& pixels : common) append(pixels);
    const auto& instances = level.instances();
    visible_.reserve(instances.cells.size()+instances.entities.size());
}

SpriteBatch LevelSprites::visible(const VisitedCells& visited, const Level& level, const ItemCatalog& items, std::uint64_t ticks) {
    const auto seen = [&](int x, int y) {
        return x >= 0 && x < 128 && y >= 0 && y < 128 &&
               visited[y * 128 + x].load(std::memory_order_relaxed);
    };
    visible_.clear();
    // N_NORM 0CA8 and 2895–28EA. Type 1 precedes type 4 on depth ties.
    const auto& cells=level.instances().cells;
    for (unsigned i=0;i<cells.size();++i) {
        const auto& cell=cells[i];
        if (!seen(cell.raw[0],cell.raw[1])) continue;
        visible_.push_back({cell.x(),cell.y(),cell.base(),cell.group(),level.scene_light(cell.raw[0],cell.raw[1]),
                            {},false,{},{},i});
    }
    const auto steps=ticks/60;
    // Type 5 follows the type 1 list and precedes panels and entities.
    for (const auto& object : level.ground_objects()) {
        const auto x=object.raw[1], y=object.raw[2];
        if (!seen(x,y)) continue;
        const auto& item=items.items.at(object.id());
        const vortex::FrameSequence cycle{item.frameCount,vortex::Playback::loop};
        const auto phase=std::uint8_t(cycle.sample(steps+item.initialPhase).frame);
        visible_.push_back({object.x(),object.y(),std::uint16_t(commonBase_+item.spriteBase),
                            phase,level.scene_light(x,y),{},false,{}});
    }
    // Type 3 follows floor objects and precedes panels. N_NORM walks newest first.
    const auto& shots=level.projectiles.records();
    for (auto it=shots.rbegin();it!=shots.rend();++it) {
        const auto& p=*it;
        if (p.firstFrame) continue;
        const int x=p.x>>16,y=p.y>>16;
        if (!vortex::anyNeighbor(128,128,x,y,1,true,seen)) continue;
        const auto& flight=items.items.at(p.type);
        const vortex::FrameSequence cycle{flight.frameCount,vortex::Playback::loop};
        const unsigned image=p.impact ? p.impact_frame() : flight.spriteBase+cycle.sample(steps+flight.initialPhase).frame;
        visible_.push_back({int(p.x),int(p.y),std::uint16_t(commonBase_+image),0,0xff,{},false,0});
    }
    const auto cell_count=visible_.size();
    for (unsigned index=0;index<level.instances().entities.size();++index) {
        const auto& entity=level.instances().entities[index];
        if ((entity.flags() & 2) && entity.state()<3) continue;
        const int x=entity.cell_x(),y=entity.cell_y();
        if (!vortex::anyNeighbor(128,128,x,y,1,true,seen)) continue;
        const auto frames=entity.current_frames();
        const auto facing=frames.directional ? std::optional(entity.orientation()) : std::nullopt;
        auto base=frames.first;
        auto phase=entity.group();
        if (entity.state()>=4 && entity.direction_selector()==1) {
            // N_NORM adds the phase in CL before adding the 16-bit profile base.
            phase=static_cast<std::uint8_t>(base-entity.base()+phase);
            base=entity.base();
        }
        visible_.push_back({entity.x(),entity.y(),base,phase,level.scene_light(x,y),facing,
                            entity.effect()>=0x80 && entity.effect()!=0xff,{},
                            (entity.state()>=4 || (entity.flags()&1))?std::nullopt:std::optional<bool>(entity.allied()),{},index});
    }
    return {bank_, visible_, cell_count};
}
}
