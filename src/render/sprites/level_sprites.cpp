#include "render/sprites/level_sprites.h"
#include "world/level.h"
#include "resources/item_catalog.h"

#include <stdexcept>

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
        visible_.push_back({cell.x(),cell.y(),cell.base(),cell.group(),level.attribute(cell.raw[0],cell.raw[1],0),
                            {},false,{},{},i});
    }
    // Type 5 follows the type 1 list and precedes panels and entities.
    for (const auto& object : level.ground_objects()) {
        const auto x=object.raw[1], y=object.raw[2];
        if (!seen(x,y)) continue;
        const auto& item=items.items.at(object.id());
        const auto phase=std::uint8_t(((ticks / 60)+item.initialPhase)%item.frameCount);
        visible_.push_back({object.x(),object.y(),std::uint16_t(commonBase_+item.spriteBase),
                            phase,level.attribute(x,y,0),{},false,{}});
    }
    // Type 3 follows floor objects and precedes panels. N_NORM walks newest first.
    const auto& shots=level.projectiles.records();
    for (auto it=shots.rbegin();it!=shots.rend();++it) {
        const auto& p=*it;
        if (p.firstFrame) continue;
        const int x=p.x>>16,y=p.y>>16;
        bool visible=false;
        for (int dy=-1;dy<=1 && !visible;++dy)
            visible=seen(x-1,y+dy) || seen(x,y+dy) || seen(x+1,y+dy);
        if (!visible) continue;
        const auto& flight=items.items.at(p.type);
        const unsigned image=p.impact?p.impact_frame():flight.spriteBase+flight.initialPhase;
        visible_.push_back({int(p.x),int(p.y),std::uint16_t(commonBase_+image),0,0xff,{},false,0});
    }
    const auto cell_count=visible_.size();
    for (unsigned index=0;index<level.instances().entities.size();++index) {
        const auto& entity=level.instances().entities[index];
        if ((entity.flags() & 2) && (entity.dispatch() & 7)<3) continue;
        const int x=entity.cell_x(),y=entity.cell_y();
        bool found=false;
        for (int dy=-1; dy<=1 && !found; ++dy)
            found=seen(x-1,y+dy) || seen(x,y+dy) || seen(x+1,y+dy);
        if (!found) continue;
        if (entity.dispatch()!=0 || entity.direction_selector()>1)
            throw std::runtime_error("Unknown stored entity sprite selector");
        const auto facing=entity.direction_selector()?std::optional(entity.orientation()):std::nullopt;
        visible_.push_back({entity.x(),entity.y(),entity.base(),entity.group(),level.attribute(x,y,0),facing,
                            entity.effect()>=0x80 && entity.effect()!=0xff,{},
                            (entity.flags()&1)?std::nullopt:std::optional<bool>(entity.flags()>=0x80),{},index});
    }
    return {bank_, visible_, cell_count};
}
}
