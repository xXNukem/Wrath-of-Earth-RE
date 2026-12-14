#pragma once
#include "geometry/camera.h"
#include "render/hud_state.h"
#include "render/hud_panel_playback.h"
#include "render/hud_portrait.h"
#include "resources/level_data.h"
#include "resources/hud_resources.h"
#include <vortex/core/graphics/indexed_layers.h>
#include <vortex/core/rational_time.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

namespace woe {
class Level;

// Retained DOS instruments in 912Ah dispatch order. Repaint only old and new
// bounds of changed pieces, replaying overlapping pieces in the same order.
class HudInstruments {
public:
    void configure(int width,bool frame,const HudResources&);
    bool update(const HudResources&, const Level&, CameraPose, ColumnRay, unsigned stridePhase,
                std::uint64_t elapsedTicks, const HudReadouts&, const std::array<std::uint32_t,256>&,
                const std::vector<std::uint32_t>& background, std::vector<std::uint32_t>& layer,
                double magnification=1);
    void reset();
    void invalidate_text();
    void recolor(const std::array<std::uint32_t,256>& palette,std::vector<std::uint32_t>& background,
                 std::vector<std::uint32_t>& layer);
private:
    // Slot order is paint order. Each explicit gap reserves a run of related patches.
    enum Slot {
        substrate, mode, message, talkIcon, groundName, pickupIcon, modeName, gauge0, transition = gauge0 + 6,
        map = transition + 65, marks, places, marker, compass, stride, coordinateX, coordinateY, needle,
        contact, mapButtons, radius, radarFace, radarDots, aimCandidate, sightMark,
        armingStatus = sightMark + 4, lockStatus, targetInfo, weaponRow = targetInfo + 4,
        weaponAmmo = weaponRow + 7, weaponIcon = weaponAmmo + 3, weaponStats, systemLabel,
        systemDiagram = systemLabel + 8, systemGauge, inventoryRow, inventoryIcon = inventoryRow + 10,
        inventoryDrop, inventoryUse, compactIcon, timerTitle, timerValue, prompt, portrait, cursor, count
    };
    std::vector<std::uint8_t> drawing_;
    int width_=HudScreen::width;
    bool classic() const { return frame_ && width_==HudScreen::width; }
    bool frame_=true;
    int inset() const { return (width_-HudScreen::width)/2; }
    int frameColumn(int x) const;
    int cursorColumn(int x,int y) const;
    vortex::IndexedLayers layers_{count};
    std::vector<int> radarPoints_;
    template<class Draw,class Signature=std::initializer_list<int>> void set(Slot,vortex::IndexedRect,int,const Signature&,Draw);
    void drawLabels(const HudResources&, const HudReadouts&);
    void drawNavigation(const HudResources&, const Level&, CameraPose, ColumnRay, unsigned stridePhase,
                        const HudReadouts&, bool blink);
    void drawCountdown(const HudResources&, const Level&, const HudReadouts&);
    void drawCursor(const HudResources&, const HudReadouts&);
    void drawWeapons(const HudResources&,const HudReadouts&);
    void drawRadar(const HudResources&,const Level&,CameraPose,ColumnRay,std::uint64_t,const HudReadouts&);
    double magnification_=1;
    int project(int column) const;
    void drawContact(Slot,const HudResources&,HudContact,int offset,bool identify);
    void drawSight(const HudResources&,const HudReadouts&);
    void hide(Slot);
    vortex::ActiveClock clock_{true,0};
    HudPanelPlayback standalone_;
    const HudPanelPlayback& panels(const HudReadouts& s) const { return s.playback ? *s.playback : standalone_; }
    vortex::SampleInterval portraitInterval_;
    std::optional<HudReadouts::Speaker> speaker_;
    HudFace face_;
    std::optional<MapLegend> legend_;
    HudResources::Text lastMessage_;
    std::string lastAction_;
    HudTextInk lastInk_=HudTextInk::normal;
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
