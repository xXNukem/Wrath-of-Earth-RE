#include <vortex/core/rational_time.h>
#include "player/collision.h"
#include "player/player_motion.h"
#include "world/level.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace woe {
std::uint16_t MotionClock::ticks(std::chrono::nanoseconds elapsed) {
    if (elapsed.count()<0) throw std::invalid_argument("Negative movement time");
    return static_cast<std::uint16_t>(vortex::elapsedTicks(elapsed.count(),1193182,4659,remainder_));
}

namespace {
int terrain(const Level& level,CameraPose p) {
    constexpr int table[]={2560,2880,3291,3840,4608,5760,7680,11520,
                           23040,23040,23040,23040,23040,23040,23040,23040};
    if ((p.x>>16)>=128 || (p.y>>16)>=128) return table[0];
    return table[level.attribute(p.x>>16,p.y>>16,5)>>4];
}

// IMUL followed by SHRD AX,DX,count retains the low word of the shifted product.
unsigned shifted_product(int speed,std::uint16_t ticks,unsigned count) {
    const int signedTicks=ticks<32768 ? ticks : int(ticks)-65536;
    return std::uint16_t(std::uint32_t(speed*signedTicks)>>count);
}
unsigned budget(int speed,std::uint16_t ticks) {
    return speed ? std::uint16_t(1+shifted_product(std::abs(speed),ticks,14)) : 0;
}
// 371Dh spends one terrain step after the two voluntary channels. An active
// cell requests another pass even when collision vetoes this step.
bool environmental_step(const Level& level,CameraPose& pose) {
    const unsigned x=pose.x>>16, y=pose.y>>16;
    if (x>=128 || y>=128) return false;
    const unsigned code=level.attribute(x,y,9)&15;
    if (code<10 || code>13) return false;
    const bool alongY=code&1;
    move_player_axis(level,alongY,alongY ? pose.y : pose.x,alongY ? pose.x : pose.y,
                     code<12 ? 0x400 : -0x400);
    return true;
}

}

void PlayerMotion::Stepper::prepare(const CameraProjection& projection,int angle) {
    if (heading!=angle) {
        heading=angle;
        const auto direction=projection.direction(angle);
        const int x=std::abs(direction.dx), y=std::abs(direction.dy);
        yFirst=!x || (y && ((angle+512)&1024));
        axial=!x || !y;
        // The DOS heading chooses the first axis on equal components.
        line=vortex::IncrementalLine(yFirst ? y : x,yFirst ? x : y);
    }
}

void PlayerMotion::Stepper::advance(CameraPose& p,const Level& level,bool reverse,unsigned& remaining) {
    const unsigned quadrant=((heading+(reverse ? 2048 : 0))&4095)/1024;
    const int dx=(quadrant==1 || quadrant==2) ? -1024 : 1024;
    const int dy=quadrant>=2 ? -1024 : 1024;
    auto& first = yFirst ? p.y : p.x;
    auto& second = yFirst ? p.x : p.y;
    std::int64_t attempted=first;
    --remaining;
    line.advance([&](bool secondary,int) {
        if (secondary) move_player_axis(level,!yFirst,second,attempted,yFirst ? dx : dy);
        else {
            attempted=move_player_axis(level,yFirst,first,second,yFirst ? dy : dx);
            if (axial && first!=attempted) remaining=0; // 3AFC ends this channel's budget.
        }
        return true;
    });
}

void PlayerMotion::update(MotionInput input,std::uint16_t ticks,const Level& level,const CameraProjection& projection,
                          const std::function<bool(CameraPose)>& continueAfterStep) {
    const int increment=terrain(level,pose_)>>3;
    const int factor=input.fast ? 2 : 1;
    auto next=*this;
    auto& speed=next.longitudinal_;
    if (input.visorSpeed) speed=*input.visorSpeed;
    if (input.backward) speed=std::min(speed+increment,0x10e0*factor);
    if (input.forward) speed=std::max(speed-increment,-0x21c0*factor);
    // The second directional action overwrites the first if both are held.
    const int side=input.turnRight ? -1 : int(input.turnLeft);
    auto& turn=next.turnSpeed_;
    turn=input.visorTurn.value_or(0);
    if (!input.strafe && side) turn=side*0x400*factor;
    const int strafe=input.strafe && side ? (input.turnLeft ? -1 : 1)
                                         : int(input.strafeRight)-int(input.strafeLeft);
    auto& lateral=next.strafeSpeed_;
    lateral=input.visorStrafe.value_or(0);
    if (strafe) lateral=strafe*0x10e0*factor;
    auto& p=next.pose_;
    p.heading=(p.heading+unsigned(input.mouseTurn)+shifted_product(turn,ticks,8))&4095;
    next.forward_.prepare(projection,p.heading);
    next.lateral_.prepare(projection,(p.heading+1024)&4095);
    auto f=budget(speed,ticks), l=budget(lateral,ticks);
    auto drift=budget(0x2000,ticks);
    while (f || l || drift) {
        if (f) {
            next.forward_.advance(p,level,speed>0,f);
        }
        if (l) {
            // The DOS lateral direction adjustment preserves the sign in this range.
            next.lateral_.advance(p,level,lateral>0,l);
        }
        if (drift) {
            --drift;
            if (!environmental_step(level,p) && !f && !l) drift=0;
        }
        if (continueAfterStep && !continueAfterStep(p)) break;
    }
    // 3848h consumes elapsed IRQ ticks before longitudinal decay.
    if (speed || lateral) {
        constexpr int rows[]={-6,-6,-5,-5,-4,-3,-2,-1,0,-1,-2,-3,-4,-5,-5,-6};
        const auto fast=[](int v){return v < -0x2d10 || v >= 0x2d10;};
        const auto amount=ticks*(fast(speed) || fast(lateral) ? 2u:1u);
        next.bobTicks_+=amount;
        if (next.bobTicks_>=16) {
            const unsigned steps=next.bobTicks_/16;
            // The hand changes whenever the 16-position cycle passes phase eight.
            const unsigned fromMidpoint=(next.bobPhase_+8)%16;
            if (((fromMidpoint+steps)/16)&1)
                next.rightHandMoves_=!next.rightHandMoves_;
            next.bobPhase_=(next.bobPhase_+steps)%16;
            next.bobRows_=rows[next.bobPhase_];
            next.bobTicks_%=16;
        }
    } else {
        next.bobPhase_=0;
        next.bobRows_+=(-3>next.bobRows_)-(-3<next.bobRows_);
    }
    if (speed) {
        const int decay=terrain(level,p)>>4;
        speed=speed>0 ? std::max(0,speed-decay) : std::min(0,speed+decay);
    }
    next.stridePhase_ = std::uint16_t(next.stridePhase_ + speed);
    *this=next;
}
}
