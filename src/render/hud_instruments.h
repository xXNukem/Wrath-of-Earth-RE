#pragma once
#include "geometry/camera.h"
#include "render/hud_panel_playback.h"
#include "render/hud_portrait.h"
#include "resources/level_data.h"
#include "resources/hud_resources.h"
#include <vortex/core/graphics/indexed_blit.h>
#include <vortex/core/rational_time.h>

namespace woe {
class Level;

// Retained DOS instruments in 912Ah dispatch order. Repaint only old and new
// bounds of changed pieces, replaying overlapping pieces in the same order.
class HudInstruments {
public:
    void update(const HudResources&, const Level&, CameraPose, ColumnRay, unsigned stridePhase,
                std::uint64_t elapsedTicks, const HudReadouts&, const std::array<std::uint32_t,256>&,
                const std::vector<std::uint32_t>& background, std::vector<std::uint32_t>& layer);
    void reset();
    void palette_changed() { dirty_.push_back({0,0,320,240}); }
private:
    struct Patch {
        vortex::IndexedRect box{};
        std::vector<std::uint8_t> pixels;
        int key=0;
        std::vector<int> signature;
    };
    enum Slot { mode, message, talkIcon, groundName, pickupIcon, modeName, gauge0, transition=gauge0+6, map=transition+65, marks, places, marker, compass, stride,
                coordinateX, coordinateY, needle, contact, mapButtons, radius, systemLabel, systemDiagram=systemLabel+8, systemGauge, inventoryRow, inventoryIcon=inventoryRow+10, inventoryDrop, inventoryUse, compactIcon, timerTitle, timerValue, portrait, cursor, count };
    std::array<Patch,count> patches_;
    std::vector<vortex::IndexedRect> dirty_;
    template<class Draw> void set(Slot,vortex::IndexedRect,int,std::initializer_list<int>,Draw);
    void hide(Slot);
    std::uint64_t lastTicks_{};
    bool firstUpdate_=true;
    HudPanelPlayback standalone_;
    const HudPanelPlayback& panels(const HudReadouts& s) const { return s.playback ? *s.playback : standalone_; }
    vortex::SampleInterval portraitInterval_;
    std::optional<HudReadouts::Speaker> speaker_;
    HudFace face_;
    std::uint64_t mapRevision_{};
    std::optional<MapLegend> legend_;
    HudResources::Text lastMessage_;
    HudTextInk lastInk_=HudTextInk::normal;
    std::array<std::optional<HudPoint>,26> lastMarks_{};
    void drawTransitions(const HudResources&,const HudPanelPlayback&);
    void drawInventory(const HudResources&,const HudReadouts&);
    void drawSystems(const HudResources&,const HudReadouts&);
    void drawGauges(const HudResources&,const HudReadouts&,bool blink);
    void drawSearch(const HudResources&,CameraPose,unsigned stride,const HudReadouts&);
    void drawAutomap(const HudResources&,CameraPose,ColumnRay,const HudReadouts&);
    void drawPortrait(const HudResources&,const HudReadouts&,std::uint64_t elapsed);
    void repaint(const std::array<std::uint32_t,256>&,const std::vector<std::uint32_t>&,
                 std::vector<std::uint32_t>&);
    void drawMap(const HudResources&,const Level&,CameraPose,const HudReadouts&,bool blink);
};
}
