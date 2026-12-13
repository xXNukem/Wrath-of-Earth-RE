#include "app/hud_session.h"
#include <vortex/core/graphics/indexed_blit.h>
#include <algorithm>
#include <stdexcept>

namespace woe {
HudSession::HudSession(const HudResources& resources,GameRandom& random,const PlayerState& player,Sonar& sonar,RscArchive& archive)
    :campaign(archive,resources.scrollPalette,resources.defeat),resources_(resources),random_(random),sonar_(sonar) {
    state.player=&player;
    state.sonar=&sonar;
    state.playback=&playback_;
    state.randomByte=[this]{return random_.next();};
    state.cursor=pointer_.position();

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
    script_.reset();
    page={};
    messages_={};
    head_=tail_=0;
    message_.reset();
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
        script_.reset();
        if (page.screen>=0) change_page(-1);
        campaign.start_defeat();
    }
}

void HudSession::execute() {
    while (!result && !campaign.active() && !script_.playing() && !program_.empty()) {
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
        case HudOpcode::conversation: {
            change_page(4);
            std::replace(cmd.glyphs.begin(),cmd.glyphs.end(),std::uint8_t{44},std::uint8_t{254});
            page.drawing.push_back({HudOpcode::text,{},0,std::move(cmd.glyphs)});
            const auto ticks=std::uint16_t(cmd.duration);
            script_.start({{Phase::conversation,1,vortex::StageGate::confirm,
                            std::max<std::uint16_t>(1,ticks),false,std::min<std::uint16_t>(0x500,ticks)}},Phase::ready);
            break;
        }
        case HudOpcode::wait:
            portraitInterval_={};
            // A strict word comparison with FFFFh can only finish on input.
            script_.start({{Phase::wait,1,vortex::StageGate::confirm,std::uint16_t(cmd.args[0]+1)}},Phase::ready);
            break;
        case HudOpcode::restore: case HudOpcode::screen:
            nextScreen_=cmd.op==HudOpcode::restore ? -1 : int(cmd.args[0]);
            startBlack_=page.generation==0;
            if (page.screen<0) change_page(4);
            page.fadingOut=true;
            if (startBlack_) page.light=0;
            fade_={};
            script_.start({{Phase::fadeOut,24},{Phase::fadeIn,24}},Phase::ready);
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
    else if (script_.stage()==Phase::conversation || script_.stage()==Phase::wait) step_page(true);
}
void HudSession::step_page(bool confirm) {
    const auto phase=script_.stage();
    if (phase==Phase::wait && !confirm && portraitInterval_.advance(1,25)) {
        face_.next(resources_,state.randomByte);
        page.mouth=face_.mouth;
        page.eyes=face_.eyes;
        page.portrait=portraitBank_;
    }
    const bool fading=phase==Phase::fadeIn || phase==Phase::fadeOut;
    // 3B78h clocks the palette from retrace, retaining the fractional phase at 3C06h.
    const bool pulse=fading && fade_.sample(60*4659,1193182).has_value();
    const auto change=script_.advance(confirm?0:1,pulse,confirm);
    if (!change.advanced) return;
    if (change.complete) {
        if (phase==Phase::fadeIn) page.light=25;
        if (phase==Phase::conversation || (phase==Phase::fadeIn && nextScreen_<0)) change_page(-1);
        execute();
    } else if (change.entered) {
        change_page(nextScreen_<0?4:nextScreen_);
        page.light=0;
        page.fadingOut=false;
    } else page.light=phase==Phase::fadeIn?script_.frame():(startBlack_?0:25-script_.frame());
}
void HudSession::advance(unsigned ticks) {
    for (unsigned i=0;i<ticks && modal();++i) {
        if (campaign.active()) {
            campaign.tick();
            if (!campaign.active()) execute();
        } else if (script_.playing()) step_page(false);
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
    using Clip=decltype(message_)::Clip;
    const Clip hold{Message::hold,1,vortex::StageGate::interval,std::uint64_t(m.duration)+1};
    if (m.args[1])
        message_.start({{Message::noise,5},{Message::display},hold,{Message::noise,5},{Message::remove}},Message::idle);
    else message_.start({{Message::display},hold,{Message::remove}},Message::idle);
}
void HudSession::previous_message() {
    const auto slot=(tail_+7)&7;
    if (slot==head_ || !messages_[slot]) return;
    tail_=slot;
    begin_message();
}
void HudSession::step_message(unsigned ticks) {
    if (tail_==head_ || !message_.playing()) return;
    const auto& m=*messages_[tail_];
    const auto stage=message_.stage();
    if (!message_.advance(ticks).advanced) return;
    if (stage==Message::display) {
        state.message=m.glyphs;
        if (m.args[1]) {
            const unsigned bank=m.args[1];
            if ((bank&255)!='F' || bank>>8<'0' || bank>>8>'5') throw std::runtime_error("Invalid message portrait");
            face_={};
            state.face=std::array<int,2>{0,0};
            state.speaker=HudReadouts::Speaker{(bank>>8)-'0',++serial_};
        } else {state.speaker.reset(); state.face.reset();}
        state.noise.reset();
    } else if (stage==Message::hold) {
        state.message.clear();
        state.face.reset();
        state.speaker.reset();
    } else if (stage==Message::remove) {
        tail_=(tail_+1)&7;
        state.noise.reset();
        if (tail_!=head_) begin_message();
    } else {
        state.noise.emplace();
        vortex::generateIndexed(state.noise->data(),48,48,48,vortex::PixelOrder::columns,
            [&](int,int){ return (random_.next()&6)+4; });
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
        const bool horizontal=handler==HudAction::panLeft || handler==HudAction::panRight;
        const int delta=handler==HudAction::panRight || handler==HudAction::panUp ? 1 : -1;
        state.mapOrigin=fullMap.origin(cell,state.mapOrigin,
            horizontal ? HudPoint{delta,0} : HudPoint{0,delta});
        break;
    }
    case HudAction::radius: sonar_.adjust(1); break;
    case HudAction::mark:
        vortex::addMapMark(state.mapMarks,nextMark_,cell);
        break;
    case HudAction::clear: state.mapMarks={}; nextMark_=0; break;
    case HudAction::scan: sonar_.request(); break;
    default: break;
    }
}
void HudSession::move(float dx,float dy) {
    if (modal()) return;
    state.cursor=pointer_.move(dx,dy);
}
void HudSession::focus_lost() { pointer_.drag(false); heldPan_=HudAction::none; }
unsigned HudSession::movement_region() const {
    const auto hit=vortex::input::firstRegion(pointer_.position(),resources_.cursor_regions);
    return hit ? resources_.cursor_regions[*hit].cursor : 8;
}
bool HudSession::button(unsigned event,CameraPose pose,const std::function<void()>& useScenario) {
    if (modal()) return false;
    bool use=false;
    const auto dispatch=[&](const auto& areas) {
        pointer_.dispatch(areas,event,bool(event&128),[&](const auto& r) {
            const auto code=static_cast<unsigned>(r.handler);
            if (code==0xb8e0 || (code>=0xb8f1 && code<=0xb90a)) {
                if (selectWeapon) selectWeapon(code==0xb8e0 ? 0 : 1+(code-0xb8f1)/5);
                return;
            }
            if (code>=0xb910 && code<=0xb948) { state.selectedSystem=(code-0xb910)/8; return; }
            if (code>=0xb950 && code<=0xb998) {
                if (selectSlot) selectSlot((code-0xb950)/8);
                return;
            }
            switch (r.handler) {
            case HudAction::drag: pointer_.drag(true); break;
            case HudAction::release: heldPan_=HudAction::none; if (event==129) pointer_.drag(false); break;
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
        });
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
