#pragma once
#include "app/campaign_presentation.h"
#include "render/hud_page.h"
#include "render/hud_panel_playback.h"
#include "render/hud_portrait.h"
#include "resources/game_random.h"
#include "resources/hud_resources.h"
#include "world/camera_pose.h"

#include <vortex/core/rational_time.h>
#include <vortex/core/timeline.h>
#include <vortex/input/pointer.h>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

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
    bool modal() const { return campaign.active() || page.screen>=0 || script_.stage()==Phase::wait; }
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
    void compact() { state.compact = !state.compact; }
    void contrast(int delta);
    void map_action(HudAction handler,CameraPose);
    void show_cursor(bool visible);
    unsigned movement_region(bool legacyReplay = false) const;
    bool dragging() const { return pointer_.dragging(); }
    std::function<void()> requestInfrared, requestPickup, requestObjectScript, requestDrop, requestItemUse;
    std::function<void(unsigned)> selectSlot, selectWeapon;
private:
    const HudResources& resources_;
    GameRandom& random_;
    Sonar& sonar_;
    HudPanelPlayback playback_;
    vortex::input::Pointer pointer_{160,120,{8,8,312,190},vortex::input::PointerLimits{32,8,287,171}};
    unsigned nextMark_{};
    HudAction heldPan_{};
    std::deque<HudCommand> program_;
    enum class Phase { ready, fadeOut, fadeIn, wait, conversation };
    vortex::StageSequence<Phase,std::uint16_t> script_{Phase::ready};
    int nextScreen_{};
    vortex::FractionalFrames fade_;
    unsigned portraitBank_{};
    bool startBlack_{};
    HudFace face_;
    vortex::SampleInterval portraitInterval_;
    static constexpr unsigned messageSlots = 8;
    std::array<std::optional<HudCommand>, messageSlots> messages_;
    unsigned head_{},tail_{};
    enum class Message { noise,display,hold,remove,idle };
    vortex::StageSequence<Message,std::uint64_t> message_{Message::idle};
    std::uint64_t serial_{};
    void execute();
    void begin_conversation(HudCommand& command);
    void begin_fade(int screen);
    bool select_button(HudAction action);
    void activate_button(HudAction action, unsigned event, CameraPose pose);
    void step_page(bool confirm);
    void begin_message();
    void step_message(unsigned ticks);
    void change_page(int screen);
};
}
