#include "game/player_motion.h"
#include "resources/level.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace woe {
std::uint16_t MotionClock::ticks(std::chrono::nanoseconds elapsed) {
    if (elapsed.count()<0) throw std::invalid_argument("Negative movement time");
    constexpr std::uint64_t hz=1193182, divisor=4659, billion=1000000000;
    const auto ns=static_cast<std::uint64_t>(elapsed.count());
    const auto cycles=(ns/billion)*hz;
    const auto fraction=(cycles%divisor)*billion+(ns%billion)*hz+remainder_;
    remainder_=fraction%(divisor*billion);
    return static_cast<std::uint16_t>(cycles/divisor+fraction/(divisor*billion));
}

namespace {
int terrain(const Level& level,CameraPose p) {
    constexpr int table[]={2560,2880,3291,3840,4608,5760,7680,11520,
                           23040,23040,23040,23040,23040,23040,23040,23040};
    if ((p.x>>16)>=128 || (p.y>>16)>=128) return table[0];
    return table[level.attribute(p.x>>16,p.y>>16,5)>>4];
}

constexpr int footprint = 0x6400;

bool passable(const Level& level, bool alongY, std::int64_t edge,
              std::int64_t side, int span) {
    constexpr int extent = 128 << 16;
    if (edge < 0 || side < 0 || edge >= extent || side >= extent) return false;
    const auto x = alongY ? side : edge;
    const auto y = alongY ? edge : side;
    const int u = edge & 0xffff;
    const int v = side & 0xffff;
    const int kind = level.attribute(x >> 16, y >> 16, 9) >> 4;
    switch (kind) {
    case 0: case 5: case 6: case 7:
        return true;
    case 1:
        return u < 0x4000 || u >= 0xc000 ||
               (span >= 0 ? v > 0xc000 : v < 0x4000);
    case 3: case 9:
    case 4: case 10: {
        const int start = v >> 10;
        const int end = start + span;
        const int target = (kind == 4 || kind == 10) ? 63 - (u >> 10) : u >> 10;
        return target < std::min(start, end) || target > std::max(start, end);
    }
    default:
        return false;
    }
}

void try_axis(const Level& level, CameraPose& pose, bool alongY, int delta) {
    auto& axis = alongY ? pose.y : pose.x;
    const std::int64_t cross = alongY ? pose.x : pose.y;
    const auto candidate = std::int64_t(axis) + delta;
    const auto edge = candidate + (delta > 0 ? footprint : -footprint);
    const auto first = cross - footprint;
    // The original counts 51 transverse units, including the first endpoint.
    constexpr int width = 51;
    const int span = std::min(width, 64 - (static_cast<std::uint16_t>(first) >> 10));
    if (!passable(level, alongY, edge, first, span)) return;
    if (span < width && !passable(level, alongY, edge, cross + footprint, span - width)) return;
    axis = static_cast<std::uint32_t>(candidate);
}

// IMUL followed by SHRD AX,DX,count retains the low word of the shifted product.
unsigned shifted_product(int speed,std::uint16_t ticks,unsigned count) {
    const int signedTicks=ticks<32768 ? ticks : int(ticks)-65536;
    return std::uint16_t(std::uint32_t(speed*signedTicks)>>count);
}
unsigned budget(int speed,std::uint16_t ticks) {
    return speed ? std::uint16_t(1+shifted_product(std::abs(speed),ticks,14)) : 0;
}
}

void PlayerMotion::Stepper::prepare(const CameraProjection& projection,int angle) {
    if (heading!=angle) {
        heading=angle;
        const auto direction=projection.direction(angle);
        const int x=std::abs(direction.dx), y=std::abs(direction.dy);
        yFirst=!x || (y && ((angle+512)&1024));
        major=yFirst ? y : x;
        minor=yFirst ? x : y;
        error=2*minor-major;
    }
}

void PlayerMotion::Stepper::advance(CameraPose& p,const Level& level,bool reverse) {
    const unsigned quadrant=((heading+(reverse ? 2048 : 0))&4095)/1024;
    const int dx=(quadrant==1 || quadrant==2) ? -1024 : 1024;
    const int dy=quadrant>=2 ? -1024 : 1024;
    try_axis(level,p,yFirst,yFirst ? dy : dx);
    if (!minor) return;
    if (error>=0) {
        try_axis(level,p,!yFirst,yFirst ? dx : dy);
        error-=2*major;
    }
    error+=2*minor;
}

void PlayerMotion::update(MotionInput input,std::uint16_t ticks,const Level& level,const CameraProjection& projection) {
    const int increment=terrain(level,pose_)>>3;
    const int factor=input.fast ? 2 : 1;
    auto next=*this;
    auto& speed=next.longitudinal_;
    if (input.backward) speed=std::min(speed+increment,0x10e0*factor);
    if (input.forward) speed=std::max(speed-increment,-0x21c0*factor);
    // The second directional action overwrites the first if both are held.
    const int side=input.turnRight ? -1 : int(input.turnLeft);
    const int turn=input.strafe ? 0 : side*0x400*factor;
    const int strafe=input.strafe ? -side : int(input.strafeRight)-int(input.strafeLeft);
    const int lateral=strafe*0x10e0*factor;
    auto& p=next.pose_;
    p.heading=(p.heading+unsigned(input.mouseTurn)+shifted_product(turn,ticks,8))&4095;
    next.forward_.prepare(projection,p.heading);
    next.lateral_.prepare(projection,(p.heading+1024)&4095);
    auto f=budget(speed,ticks), l=budget(lateral,ticks);
    while (f || l) {
        if (f) {
            next.forward_.advance(p,level,speed>0);
            --f;
        }
        if (l) {
            // The DOS lateral direction adjustment preserves the sign in this range.
            next.lateral_.advance(p,level,lateral>0);
            --l;
        }
    }
    if (speed) {
        const int decay=terrain(level,p)>>4;
        speed=speed>0 ? std::max(0,speed-decay) : std::min(0,speed+decay);
    }
    *this=next;
}
}
