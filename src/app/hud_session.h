#pragma once
#include "render/hud_panel_playback.h"
#include "app/campaign_presentation.h"
#include "resources/hud_resources.h"
#include "resources/game_random.h"
#include "render/hud_page.h"
#include "render/hud_portrait.h"
#include "world/camera_pose.h"
#include <deque>
#include <vortex/core/rational_time.h>

namespace woe {
class HudSession {
public:
    HudSession(const HudResources&,GameRandom&,const PlayerState&,Sonar&,RscArchive&);
    void advance_instruments(unsigned ticks,const Level& level,CameraPose pose) { playback_.advance(resources_,state,ticks,level,pose,1); }
    HudSession(const HudSession&)=delete;
    HudSession& operator=(const HudSession&)=delete;
    HudReadouts state;
    HudPage page;
    CampaignPresentation campaign;
    std::optional<unsigned> result;
    void submit(std::vector<HudCommand>);
    void advance(unsigned ticks);
    bool modal() const { return campaign.active() || page.screen>=0 || phase_==Phase::wait; }
    void dismiss();
    void finish(unsigned);
    void select(HudMode);
    void change_level();
    void presented_use_hand() { if (state.useHandFrames) --state.useHandFrames; }
    void previous_message();
    // 22C8h can dispatch both a world use and a map button at the same point.
    bool button(unsigned event,CameraPose,const std::function<void()>& useScenario={});
    void move(float dx,float dy);
    void focus_lost();
    void repeat_pan(CameraPose pose);
    void cycle_mode(int delta);
    void contrast(int delta);
    void map_action(HudAction handler,CameraPose);
    unsigned movement_region() const;
    bool dragging() const { return dragging_; }
    std::function<void()> requestInfrared, requestPickup, requestObjectScript, requestDrop, requestItemUse;
    std::function<void(unsigned)> selectSlot, selectWeapon;
private:
    const HudResources& resources_;
    GameRandom& random_;
    Sonar& sonar_;
    HudPanelPlayback playback_;
    float x_=160,y_=120;
    bool dragging_{};
    unsigned nextMark_{};
    HudAction heldPan_{};
    std::deque<HudCommand> program_;
    std::uint16_t waitLimit_{},waitTicks_{};
    enum class Phase { ready, fadeOut, fadeIn, wait, conversation } phase_=Phase::ready;
    int nextScreen_{};
    vortex::FractionalFrames fade_;
    unsigned portraitBank_{};
    bool startBlack_{};
    HudFace face_;
    vortex::SampleInterval portraitInterval_;
    std::array<std::optional<HudCommand>,8> messages_;
    unsigned head_{},tail_{},messagePhase_{},messageTicks_{};
    std::uint64_t serial_{};
    void execute();
    void begin_message();
    void step_message(unsigned ticks);
    void change_page(int screen);
};
}
