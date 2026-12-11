#include "app/hud_session.h"
#include <algorithm>
#include <stdexcept>

namespace woe {
HudSession::HudSession(const HudResources& resources,GameRandom& random,const PlayerState& player,Sonar& sonar,RscArchive& archive)
    :campaign(archive,resources.scrollPalette,resources.defeat),resources_(resources),random_(random),sonar_(sonar) {
    state.player=&player;
    state.sonar=&sonar;
    state.playback=&playback_;
    state.randomByte=[this]{return random_.next();};
    state.cursor=HudPoint{160,120};

}
void HudSession::change_level() {
    campaign.reset();
    result.reset();
    state.useHandFrames=0;
    state.contact.reset();
    state.mapOrigin.reset();
    state.mapMarks={};
    nextMark_=0;
    focus_lost();
    program_.clear();
    phase_=Phase::ready;
    page={};
    messages_={};
    head_=tail_=messagePhase_=0;
    state.message.clear();
    state.speaker.reset();
    state.face.reset();
    state.noise.reset();
}

void HudSession::change_page(int screen) {
    page.screen=screen;
    ++page.generation;
    page.drawing.clear();
    page.portrait.reset();
}
void HudSession::submit(std::vector<HudCommand> commands) {
    for (auto& command:commands) program_.push_back(std::move(command));
    execute();
}
void HudSession::finish(unsigned value) {
    result=value;
    if (value==2) {
        program_.clear();
        phase_=Phase::ready;
        if (page.screen>=0) change_page(-1);
        campaign.start_defeat();
    }
}

void HudSession::execute() {
    while (!result && !campaign.active() && phase_==Phase::ready && !program_.empty()) {
        auto cmd=std::move(program_.front());
        program_.pop_front();
        switch (cmd.op) {
        case HudOpcode::useHand: state.useHandFrames=5; break;
        case HudOpcode::movie: campaign.movie(cmd.args[0],cmd.args[1]); break;
        case HudOpcode::whiteFlash: campaign.flash(); break;
        case HudOpcode::transitionFade: campaign.fade_out(); break;
        case HudOpcode::finale:
            // 7EFDh calls the same scrolling routine twice with distinct retrace counts.
            program_.push_front({HudOpcode::scroll,{},0,{}});
            campaign.scroll(false);
            break;
        case HudOpcode::scroll: campaign.scroll(true); break;
        case HudOpcode::finish:
            finish(cmd.args[0]&255);
            break;
        case HudOpcode::message: {
            const auto slot=head_;
            messages_[slot]=std::move(cmd);
            head_=(head_+1)&7;
            if (slot==tail_) begin_message();
            break;
        }
        case HudOpcode::conversation:
            change_page(4);
            std::replace(cmd.glyphs.begin(),cmd.glyphs.end(),std::uint8_t{44},std::uint8_t{254});
            page.drawing.push_back({HudOpcode::text,{},0,std::move(cmd.glyphs)});
            waitLimit_=cmd.duration;
            waitTicks_=0;
            phase_=Phase::conversation;
            break;
        case HudOpcode::wait:
            waitLimit_=static_cast<std::uint16_t>(cmd.args[0]);
            waitTicks_=0;
            portraitInterval_={};
            phase_=Phase::wait;
            break;
        case HudOpcode::restore: case HudOpcode::screen:
            nextScreen_=cmd.op==HudOpcode::restore ? -1 : int(cmd.args[0]);
            startBlack_=page.generation==0;
            if (page.screen<0) change_page(4);
            page.fadingOut=true;
            if (startBlack_) page.light=0;
            retrace_=0;
            phase_=Phase::fadeOut;
            fadeClock_=0;
            break;
        case HudOpcode::redraw: change_page(page.screen); break;
        case HudOpcode::portrait:
            if (cmd.args[0]<0x3046 || cmd.args[0]>0x3546 || (cmd.args[0]&255)!='F')
                throw std::runtime_error("Invalid briefing portrait");
            portraitBank_=(cmd.args[0]>>8)-'0';
            face_.blink=0;
            face_.mouth=0;
            page.mouth=0;
            break;
        case HudOpcode::text:
            std::replace(cmd.glyphs.begin(),cmd.glyphs.end(),std::uint8_t{44},std::uint8_t{254});
            [[fallthrough]];
        case HudOpcode::line: page.drawing.push_back(std::move(cmd)); break;
        }
    }
    if (!campaign.active() && !result) campaign.reset();
}
void HudSession::dismiss() {
    if (campaign.active()) campaign.skip();
    else if (phase_==Phase::conversation && (waitTicks_>=0x500 || waitTicks_>=waitLimit_)) {
        change_page(-1);
        phase_=Phase::ready;
        execute();
    } else if (phase_==Phase::wait) { phase_=Phase::ready; execute(); }
}
void HudSession::advance(unsigned ticks) {
    for (unsigned i=0;i<ticks && modal();++i) {
        if (campaign.active()) {
            campaign.tick();
            if (!campaign.active()) execute();
        } else if (phase_==Phase::conversation) {
            if (++waitTicks_>=waitLimit_) dismiss();
        } else if (phase_==Phase::wait) {
            if (portraitInterval_.advance(1,25)) {
                face_.next(resources_,state.randomByte);
                page.mouth=face_.mouth;
                page.eyes=face_.eyes;
                page.portrait=portraitBank_;
            }
            if (++waitTicks_>waitLimit_) dismiss();
        } else if (phase_==Phase::fadeOut || phase_==Phase::fadeIn) {
            // 3B78h waits for VGA vertical retrace; the game timer runs at PIT/4659.
            fadeClock_+=60*4659;
            if (fadeClock_<1193182) continue;
            fadeClock_-=1193182;
            ++retrace_;
            if (retrace_==24) { // 3C06h: 24 retraces followed by the final palette write.
                retrace_=0;
                if (phase_==Phase::fadeOut) {
                    change_page(nextScreen_<0?4:nextScreen_);
                    page.light=0;
                    page.fadingOut=false;
                    phase_=Phase::fadeIn;
                } else {
                    page.light=25;
                    if (nextScreen_<0) change_page(-1);
                    phase_=Phase::ready;
                    execute();
                }
            } else {
                page.light=phase_==Phase::fadeIn?retrace_:(startBlack_?0:25-retrace_);
            }
        }
        if (!modal()) return;
    }
    if (!modal()) {
        if (portraitInterval_.advance(ticks,25) && state.speaker) {
            face_.next(resources_,state.randomByte);
            state.face=std::array<int,2>{face_.eyes,face_.mouth};
        }
        step_message(ticks);
    }
}
void HudSession::begin_message() {
    const auto& m=*messages_[tail_];
    messagePhase_=m.args[1]?1:6;
    messageTicks_=m.duration;
}
void HudSession::previous_message() {
    const auto slot=(tail_+7)&7;
    if (slot==head_ || !messages_[slot]) return;
    tail_=slot;
    begin_message();
}
void HudSession::step_message(unsigned ticks) {
    if (tail_==head_ || !messagePhase_) return;
    const auto& m=*messages_[tail_];
    if (messagePhase_==6) {
        state.message=m.glyphs;
        if (m.args[1]) {
            const unsigned bank=m.args[1];
            if ((bank&255)!='F' || bank>>8<'0' || bank>>8>'5') throw std::runtime_error("Invalid message portrait");
            face_={};
            state.face=std::array<int,2>{0,0};
            state.speaker=HudReadouts::Speaker{(bank>>8)-'0',++serial_};
        } else {state.speaker.reset(); state.face.reset();}
        state.noise.reset();
        ++messagePhase_;
    } else if (messagePhase_==7) {
        if (ticks<=messageTicks_) { messageTicks_-=ticks; return; }
        state.message.clear();
        state.face.reset();
        state.speaker.reset();
        messagePhase_=m.args[1]?8:13;
    } else if (messagePhase_==13) {
        tail_=(tail_+1)&7;
        state.noise.reset();
        messagePhase_=0;
        if (tail_!=head_) begin_message();
    } else {
        ++messagePhase_;
        state.noise.emplace();
        for (unsigned x=0;x<48;++x) for (unsigned y=0;y<48;++y)
            (*state.noise)[y*48+x]=(random_.next()&6)+4;
        ++state.noiseRevision;
    }
}
void HudSession::contrast(int delta) {
    const int value=int(state.brightness)+delta;
    if (value>100 || value<0) {
        state.contrastRamp=(state.contrastRamp+(value>100?1:3))%4;
        state.brightness=value>100?0:100;
    } else state.brightness=value;
}
void HudSession::cycle_mode(int delta) {
    select(static_cast<HudMode>((int(state.mode)+delta+7)%7));
}
void HudSession::repeat_pan(CameraPose pose) {
    if (heldPan_!=HudAction::none) map_action(heldPan_,pose);
}
void HudSession::select(HudMode mode) {
    if (state.mode!=mode) { state.mode=mode; state.selectedSystem=0; state.mapOrigin.reset(); heldPan_=HudAction::none; }
}
void HudSession::map_action(HudAction handler,CameraPose pose) {
    if (state.mode!=HudMode::automap || modal()) return;
    const HudPoint cell{int(pose.x>>16),int(pose.y>>16)};
    switch (handler) {
    case HudAction::centre: state.mapOrigin.reset(); break;
    case HudAction::panLeft: case HudAction::panRight: case HudAction::panUp: case HudAction::panDown: {
        auto origin=state.mapOrigin.value_or(HudPoint{std::clamp(cell[0]-32,0,64),std::clamp(cell[1]-32,0,64)});
        const int axis=handler==HudAction::panLeft || handler==HudAction::panRight ? 0 : 1;
        origin[axis]=std::clamp(origin[axis]+(handler==HudAction::panRight || handler==HudAction::panUp ? 1 : -1),0,64);
        state.mapOrigin=origin;
        break;
    }
    case HudAction::radius: sonar_.adjust(1); break;
    case HudAction::mark:
        if (std::find(state.mapMarks.begin(),state.mapMarks.end(),cell)==state.mapMarks.end()) {
            state.mapMarks[nextMark_]=cell;
            nextMark_=(nextMark_+1)%26;
        }
        break;
    case HudAction::clear: state.mapMarks={}; nextMark_=0; break;
    case HudAction::scan: sonar_.request(); break;
    default: break;
    }
}
void HudSession::move(float dx,float dy) {
    if (modal()) return;
    x_=std::clamp(x_+dx,dragging_?32.f:8.f,dragging_?287.f:312.f);
    y_=std::clamp(y_+dy,8.f,dragging_?171.f:190.f);
    state.cursor=HudPoint{int(x_),int(y_)};
}
void HudSession::focus_lost() { dragging_=false; heldPan_=HudAction::none; }
unsigned HudSession::movement_region() const {
    for (const auto& r:resources_.cursor_regions)
        if (x_>=r.left && int(x_)<=int(r.right) && y_>=r.top && int(y_)<=int(r.bottom)) return r.cursor;
    return 8;
}
bool HudSession::button(unsigned event,CameraPose pose,const std::function<void()>& useScenario) {
    if (modal()) return false;
    bool use=false;
    const auto dispatch=[&](const auto& areas) {
        for (const auto& r:areas) {
            if (int(x_)<int(r.left) || int(x_)>int(r.right) || int(y_)<int(r.top) || int(y_)>int(r.bottom)
                || (r.releaseOnly && !(event&128)) || (r.event!=255 && r.event!=event)) continue;
            const auto code=static_cast<unsigned>(r.handler);
            if (code==0xb8e0 || (code>=0xb8f1 && code<=0xb90a)) {
                if (selectWeapon) selectWeapon(code==0xb8e0 ? 0 : 1+(code-0xb8f1)/5);
                continue;
            }
            if (code>=0xb910 && code<=0xb948) { state.selectedSystem=(code-0xb910)/8; continue; }
            if (code>=0xb950 && code<=0xb998) {
                if (selectSlot) selectSlot((code-0xb950)/8);
                continue;
            }
            switch (r.handler) {
            case HudAction::drag: dragging_=true; break;
            case HudAction::release: heldPan_=HudAction::none; if (event==129) dragging_=false; break;
            case HudAction::use:
                use=true;
                if (useScenario) useScenario();
                break;
            case HudAction::nextMode: cycle_mode(1); break;
            case HudAction::previousMode: cycle_mode(-1); break;
            case HudAction::increaseContrast: contrast(25); break;
            case HudAction::decreaseContrast: contrast(-25); break;
            case HudAction::infrared: if (requestInfrared) requestInfrared(); break;
            case HudAction::dropItem: if (requestDrop) requestDrop(); break;
            case HudAction::useItem: if (requestItemUse) requestItemUse(); break;
            case HudAction::pickup: if (requestPickup) requestPickup(); break;
            case HudAction::objectEvent: if (requestObjectScript) requestObjectScript(); break;
            case HudAction::compact: state.compact=!state.compact; break;
            case HudAction::panLeft: case HudAction::panRight: case HudAction::panUp: case HudAction::panDown:
                heldPan_=r.handler; map_action(r.handler,pose); break;
            case HudAction::previousMessage: previous_message(); break;
            default: map_action(r.handler,pose); break;
            }
        }
    };
    dispatch(resources_.sharedAreas);
    if (state.controller()!=InstrumentStatus::offline) {
        if (state.mode==HudMode::automap) dispatch(resources_.mapAreas);
        if (state.mode==HudMode::inventory) dispatch(resources_.inventoryAreas);
        if (state.mode==HudMode::weapons) dispatch(resources_.weaponAreas);
        if (state.mode==HudMode::systems) dispatch(resources_.systemAreas);
    }
    return use;
}
}
