#include "player/player_motion.h"
#include "player/collision.h"
#include "world/level.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>

namespace woe {
namespace {
int terrain(const Level& level,CameraPose p) {
    constexpr int table[]={2560,2880,3291,3840,4608,5760,7680,11520,
                           23040,23040,23040,23040,23040,23040,23040,23040};
    if ((p.x>>16)>=128 || (p.y>>16)>=128) return table[0];
    return table[level.attribute(p.x>>16,p.y>>16,5)>>4];
}

// IMUL followed by SHRD AX,DX,count retains the low word of the shifted product.
unsigned shifted_product(std::int64_t speed, std::uint16_t ticks, unsigned count) {
    const int signedTicks=ticks<32768 ? ticks : int(ticks)-65536;
    return std::uint16_t(std::uint32_t(speed*signedTicks)>>count);
}
unsigned budget(int speed,std::uint16_t ticks) {
    if (!speed) return 0;
    const auto magnitude = std::abs(static_cast<std::int64_t>(speed));
    return static_cast<std::uint16_t>(1 + shifted_product(magnitude, ticks, 14));
}
// 371Dh spends one terrain step after the two voluntary channels. An active
// cell requests another pass even when collision vetoes this step.
std::optional<vortex::AxisDisplacement> terrain_drift(const Level& level,unsigned x,unsigned y) {
    if (x>=128 || y>=128) return {};
    const unsigned code=level.attribute(x,y,9)&15;
    if (code<10 || code>13) return {};
    return vortex::AxisDisplacement{bool(code&1),code<12 ? 0x400 : -0x400};
}

vortex::ChannelOrder channel(unsigned heading,int speed,std::uint16_t ticks) {
    const unsigned quadrant=((heading+(speed>0 ? 2048 : 0))&4095)/1024;
    const int dx=(quadrant==1 || quadrant==2) ? -1024 : 1024;
    const int dy=quadrant>=2 ? -1024 : 1024;
    return {heading,budget(speed,ticks),dx,dy};
}

// 3848h consumes elapsed IRQ ticks before longitudinal decay.
vortex::StrideTrack stride(int speed,int lateral,std::uint16_t ticks) {
    static constexpr int rows[]={-6,-6,-5,-5,-4,-3,-2,-1,0,-1,-2,-3,-4,-5,-5,-6};
    const auto fast=[](int v){return v < -0x2d10 || v >= 0x2d10;};
    std::optional<unsigned> amount;
    if (speed || lateral) amount=ticks*(fast(speed) || fast(lateral) ? 2u:1u);
    return {amount,16,8,rows,16,-3};
}
}

void PlayerMotion::update(MotionInput input,std::uint16_t ticks,const Level& level,const CameraProjection& projection,
                          const std::function<bool(CameraPose)>& continueAfterStep) {
    const std::int64_t increment = terrain(level, pose_) >> 3;
    const int factor=input.fast ? 2 : 1;
    auto next=*this;
    auto& speed=next.longitudinal_;
    if (input.visorSpeed) speed=*input.visorSpeed;
    if (input.backward) speed = static_cast<int>(std::min<std::int64_t>(speed + increment, 0x10e0 * factor));
    if (input.forward) speed = static_cast<int>(std::max<std::int64_t>(speed - increment, -0x21c0 * factor));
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
    next.motion_.advance(p.x,p.y,channel(p.heading,speed,ticks),
        channel((p.heading+1024)&4095,lateral,ticks),budget(0x2000,ticks),
        [&](unsigned heading) {
            const auto d=projection.direction(std::uint16_t(heading));
            // The DOS heading chooses the first axis on equal components.
            return vortex::ChannelSlope{d.dx,d.dy,!d.dx || (d.dy && ((heading+512)&1024))};
        },
        [&](bool vertical,auto coordinate,auto cross,int delta) {
            return player_passage(level,vertical,coordinate,cross,delta);
        },[&](auto x,auto y){return terrain_drift(level,x>>16,y>>16);},
        [&]{return !continueAfterStep || continueAfterStep(p);},stride(speed,lateral,ticks));
    if (speed) {
        const int decay=terrain(level,p)>>4;
        speed=speed>0 ? std::max(0,speed-decay) : std::min(0,speed+decay);
    }
    next.stridePhase_ = static_cast<std::uint16_t>(next.stridePhase_ + static_cast<unsigned>(speed));
    *this=next;
}
}
