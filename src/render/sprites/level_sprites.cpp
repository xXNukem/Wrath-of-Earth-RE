#include "render/sprites/level_sprites.h"
#include "resources/item_catalog.h"
#include "world/level.h"

#include <vortex/core/frame_sequence.h>
#include <vortex/core/geometry/neighborhood.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

namespace woe {
LevelSprites::LevelSprites(const Level& level, const std::vector<Sprite>& common) {
    const auto decode=[](const Sprite& pixels,auto) {
        return vortex::sprites::IndexedImageSource{{pixels.data(),pixels.size(),64,64}};
    };
    bank_.appendIndexed(level.sprites(),decode);
    commonBase_=static_cast<unsigned>(bank_.appendIndexed(common,decode));
    const auto& instances = level.instances();
    visible_.reserve(instances.cells.size()+instances.entities.size());
}

SpriteBatch LevelSprites::visible(const VisitedCells& visited, const Level& level, const ItemCatalog& items,
                                  std::uint64_t ticks, bool infrared) {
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
        visible_.push_back({cell.x(),cell.y(),cell.base(),cell.group(),{},
                            {},false,{},{},i});
    }
    const auto steps = ticks / Level::animation_interval;
    // Type 5 follows the type 1 list and precedes panels and entities.
    for (const auto& object : level.ground_objects()) {
        const auto x=object.raw[1], y=object.raw[2];
        if (!seen(x,y)) continue;
        const auto& item=items.items.at(object.id());
        const vortex::FrameSequence cycle{item.frameCount,vortex::Playback::loop};
        const auto phase=std::uint8_t(cycle.sample(steps+item.initialPhase).frame);
        visible_.push_back({object.x(),object.y(),std::uint16_t(commonBase_+item.spriteBase),
                            phase,{},{},false,{}});
    }
    // Type 3 follows floor objects and precedes panels. N_NORM walks newest first.
    level.projectiles.publish(steps,
        [&](const auto& p){return vortex::anyNeighbor(128,128,p.x>>16,p.y>>16,1,true,seen);},
        [&](const auto& p) {
            const auto& flight=items.items.at(p.type);
            return vortex::effects::FlightImages{flight.spriteBase,flight.frameCount,flight.initialPhase};
        },[&](const auto& p,unsigned image) {
            visible_.push_back({int(p.x),int(p.y),std::uint16_t(commonBase_+image),0,0xff,{},false,
                                infrared ? 31u : 0u});
        });
    const auto cell_count=visible_.size();
    for (unsigned index=0;index<level.instances().entities.size();++index) {
        const auto& entity=level.instances().entities[index];
        if (!infrared && (entity.flags() & 2) && entity.state()<3) continue;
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
        std::optional<std::uint8_t> selector;
        if (infrared) {
            // I_NORM:2B28h consumes the full byte, unlike the A5 high nibble.
            if (entity.infrared_selector() >= 16) throw std::runtime_error("Invalid infrared actor selector");
            selector = entity.infrared_selector();
        }
        visible_.push_back({entity.x(),entity.y(),base,phase,selector,facing,
                            entity.effect()>=0x80 && entity.effect()!=0xff,{},
                            (entity.state()>=4 || (entity.flags()&1))?std::nullopt:std::optional<bool>(entity.allied()),{},index});
    }
    return {bank_, visible_, cell_count};
}
}
