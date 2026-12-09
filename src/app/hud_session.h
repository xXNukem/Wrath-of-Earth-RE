#pragma once
#include "render/hud_state.h"
#include "resources/hud_resources.h"
#include "render/hud_page.h"
#include "render/hud_portrait.h"
#include "world/camera_pose.h"
#include <deque>
#include <vortex/core/rational_time.h>

namespace woe {
class HudSession {
public:
    explicit HudSession(const HudResources&);
    HudSession(const HudSession&)=delete;
    HudSession& operator=(const HudSession&)=delete;
    HudReadouts state;
    HudPage page;
    void submit(std::vector<HudCommand>);
    void advance(unsigned ticks);
    bool modal() const { return page.screen>=0 || phase_==Phase::wait; }
    void dismiss();
    void select(HudMode);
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
    std::function<void()> requestScan, requestInfrared, requestPickup, requestObjectScript;
private:
    const HudResources& resources_;
    unsigned randomIndex_;
    float x_=160,y_=120;
    bool dragging_{};
    unsigned nextMark_{};
    HudAction heldPan_{};
    std::deque<HudCommand> program_;
    std::uint16_t waitLimit_{},waitTicks_{};
    enum class Phase { ready, fadeOut, fadeIn, wait } phase_=Phase::ready;
    int nextScreen_{};
    unsigned fadeClock_{},retrace_{},portraitBank_{};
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
    std::uint8_t random();
};
}
