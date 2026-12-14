#include "test_check.h"
#include "player/player_motion.h"
#include "world/level.h"
#include "resources/rsc_archive.h"
#include "resources/texture_library.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
using namespace woe;
using woe_test::require;
void time_test() {
    using namespace std::chrono;
    MotionClock clock;
    const auto first=(4659LL*1000000000+1193181)/1193182;
    require(clock.ticks(nanoseconds(first-1))==0,"early IRQ");
    require(clock.ticks(nanoseconds(1))==1,"first IRQ");
    MotionClock split,whole;
    unsigned sum=0;
    for (int i=0;i<1000;++i) sum+=split.ticks(milliseconds(1));
    require(sum==256 && whole.ticks(seconds(1))==sum,"partitioned time");
    require(split.ticks(seconds(9))==2305 && whole.ticks(seconds(9))==2305,"fractional carry");
    MotionClock wrap;
    require(wrap.ticks(seconds(4659))==std::uint16_t(1193182),"16-bit IRQ wrap");
}

constexpr int coefficient[]={2560,2880,3291,3840,4608,5760,7680,11520,
                             23040,23040,23040,23040,23040,23040,23040,23040};
int table(const Level& level,int x,int y) { return coefficient[level.attribute(x,y,5)>>4]; }

void visor_limits(const Level& level, const CameraProjection& camera) {
    const auto start = level.start_pose();
    constexpr int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
    const auto move = [&](const MotionInput& input) {
        PlayerMotion motion(start);
        motion.update(input, 4, level, camera, [](CameraPose) { return false; });
        return motion;
    };
    MotionInput input;
    input.visorSpeed = low;
    require(move(input).longitudinal_speed() < 0, "Visor speed magnitude");
    input.forward = true;
    require(move(input).longitudinal_speed() >= -0x21c0, "Forward speed limit");
    input = {};
    input.visorSpeed = high;
    input.backward = true;
    require(move(input).longitudinal_speed() <= 0x10e0, "Reverse speed limit");
    input = {};
    input.visorTurn = high;
    input.visorStrafe = high;
    const auto turned = move(input);
    require(turned.pose().heading == ((start.heading + 4095) & 4095), "Visor turn low word");
}

void acceleration_test(const Level& level,const CameraProjection& camera) {
    visor_limits(level, camera);
    PlayerMotion walker(level.start_pose());
    MotionInput side;
    side.strafeRight=true;
    for (unsigned phase=1;phase<=24;++phase) {
        walker.update(side,16,level,camera);
        require(walker.right_hand_moves()==(phase>=8 && phase<24),"Alternating hand at stride midpoint");
    }
    MotionInput forward,back;
    forward.forward=true;
    back.backward=true;
    bool transition=false;
    for (unsigned y=1;y<127;++y) for (unsigned x=1;x<127;++x) {
        const int t=table(level,x,y);
        const CameraPose start{(x<<16)+32768,(y<<16)+32768,0};
        PlayerMotion motion(start);
        motion.update(forward,0,level,camera);
        require(motion.longitudinal_speed()==-(t>>3)+(t>>4),"acceleration or held decay");
        motion.update({},0,level,camera);
        require(motion.longitudinal_speed()==std::min(0,-(t>>3)+2*(t>>4)),"coasting decay");
        motion.update({},0,level,camera);
        require(motion.longitudinal_speed()==0,"coasting crossed zero");
        if (table(level,x+1,y)!=t && (level.attribute(x+1,y,9)>>4)==0) {
            PlayerMotion edge({(x<<16)+65535,(y<<16)+32768,0});
            edge.update(forward,0,level,camera);
            require(edge.longitudinal_speed()==std::min(0,-(t>>3)+(table(level,x+1,y)>>4)),
                  "decay must read destination terrain");
            transition=true;
        }
    }
    require(transition,"level fixture lacks terrain transition");
    for (bool fast:{false,true}) for (bool reverse:{false,true}) {
        MotionInput input=reverse ? back : forward;
        input.fast=fast;
        PlayerMotion m({64u<<16,64u<<16,0});
        for (int i=0;i<240;++i) m.update(input,0,level,camera);
        const auto p=m.pose();
        const int decay=table(level,p.x>>16,p.y>>16)>>4;
        const int limit=(fast?2:1)*(reverse?0x10e0:0x21c0);
        require(m.longitudinal_speed()==(reverse?1:-1)*(limit-decay),"speed cap");
    }
}
void rotation_test(const Level& level,const CameraProjection& camera) {
    PlayerMotion m({64u<<16,64u<<16,4090});
    MotionInput input;
    input.turnLeft=true;
    m.update(input,3,level,camera);
    require(m.pose().heading==6,"positive turn wrap");
    input.fast=input.turnRight=true;
    m.update(input,2,level,camera);
    require(m.pose().heading==4086,"negative fast turn and input priority");
    input={};
    m.update(input,400,level,camera);
    require(m.pose().heading==4086,"turn release");
}
// Place one candidate leading edge at exact 16.16 fractions in a level-000
// cell. For split probes, isolate the tested end with an open neighbour.
void interior_tests(const Level& level,const CameraProjection& camera) {
    auto probe = [&](int kind,int u,int v,bool second,bool blocked) {
        for (bool alongY : {false,true}) {
            unsigned x=0,y=0;
            bool found=false;
            for (unsigned row=2;row<126 && !found;++row) {
                for (unsigned col=2;col<126;++col) {
                    if ((level.attribute(col,row,9)>>4)!=kind) continue;
                    const int neighbour=second ? -1 : 1;
                    const int adjacent=level.attribute(col+(alongY ? neighbour : 0),
                                                       row+(alongY ? 0 : neighbour),9)>>4;
                    if ((second || (v>>10)>13) && adjacent!=0) continue;
                    x=col; y=row; found=true;
                    break;
                }
            }
            require(found,"missing isolated conditional terrain fixture");
            for (int sign : {-1,1}) {
                const unsigned axis=((alongY ? y : x)<<16)+u-sign*(0x6800+1024);
                const unsigned cross=((alongY ? x : y)<<16)+v+(second ? -0x6400 : 0x6400);
                CameraPose start{alongY ? cross : axis,alongY ? axis : cross,
                                 static_cast<std::uint16_t>(alongY ? 1024 : 0)};
                PlayerMotion motion(start);
                MotionInput input;
                input.forward=sign>0;
                input.backward=sign<0;
                motion.update(input,0,level,camera);
                const auto end=motion.pose();
                require((alongY ? end.y : end.x)==(blocked ? axis : axis+sign*1024) &&
                      (alongY ? end.x : end.y)==cross,"conditional terrain boundary");
            }
        }
    };
    probe(1,0x3fff,0,false,false);
    probe(1,0x4000,0,false,true);
    probe(1,0xbfff,0,false,true);
    probe(1,0xc000,0,false,false);
    probe(1,0x8000,0xc000,false,true);
    probe(1,0x8000,0xc001,false,false);
    probe(1,0x8000,0x3fff,true,false);
    probe(1,0x8000,0x4000,true,true);
    for (int kind : {3,4,9,10}) {
        auto diagonal = [&](int target,int side,bool second,bool blocked) {
            const int u=(kind==4 || kind==10) ? 63-target : target;
            probe(kind,(u<<10)+1023,side<<10,second,blocked);
        };
        // Single-cell probe from 58 back to 7. A split ending at 20 spans 20 to -1.
        diagonal(6,8,false,false);
        diagonal(7,8,false,true);
        diagonal(58,8,false,true);
        diagonal(59,8,false,false);
        diagonal(0,20,true,true);
        diagonal(20,20,true,true);
        diagonal(21,20,true,false);
    }
}
void collision_test(const Level& level,const CameraProjection& camera) {
    MotionInput forward;
    forward.forward=true;
    // Each level-000 starting cell faces the indicated A9 class to its east.
    struct Example { unsigned x,y,kind; };
    for (const Example e : {Example{9,1,0}, {2,1,2}, {17,1,8}}) {
        require((level.attribute(e.x+1,e.y,9)>>4)==e.kind,"collision fixture");
        const CameraPose start{((e.x+1)<<16)-0x6800-2048,(e.y<<16)+32768,0};
        PlayerMotion motion(start);
        motion.update(forward,256,level,camera);
        if (e.kind==0) require(motion.pose().x>=start.x+2048,"allowed leading edge");
        else require(motion.pose().x==start.x+1024,"must stop at last allowed increment");
    }
    // Level-000 entity 24 stands on open terrain. Approach its west and
    // south faces diagonally, placing one candidate exactly on the boundary.
    constexpr unsigned objectX = 0x7d8000, objectY = 0x58000;
    for (bool blockX : {false, true}) {
        const CameraPose start{objectX - (blockX ? 0x6800 + 1024 : 0),
                               objectY - (blockX ? 0 : 0x6800 + 1024), 512};
        PlayerMotion motion(start);
        motion.update(forward, 0, level, camera);
        require(motion.pose().x == start.x &&
              motion.pose().y == start.y + (blockX ? 1024 : 0), "ordered instance contact");
    }
    interior_tests(level,camera);
    const CameraPose contact{(3u<<16)-0x6400-1024,(1u<<16)+32768,512};
    PlayerMotion slide(contact);
    slide.update(forward,0,level,camera);
    require(slide.pose().x==contact.x && slide.pose().y==contact.y+1024,"wall slide");
    // Only the diagonal neighbour (14,2) blocks. The first accepted axis
    // moves one probe of the second axis into that cell.
    for (std::uint16_t heading : {511,512}) {
        const CameraPose corner{(14u<<16)-0x6400-1024,(2u<<16)-0x6400-1024,heading};
        PlayerMotion motion(corner);
        motion.update(forward,0,level,camera);
        require(motion.pose().x==corner.x+(heading==511 ? 1024 : 0) &&
              motion.pose().y==corner.y+(heading==512 ? 1024 : 0),"octant axis order");
    }
    constexpr unsigned far=(128u<<16)-0x6400-1;
    for (CameraPose edge : {CameraPose{0x6400,32768,2048}, {far,32768,0},
                            {32768,0x6400,3072}, {32768,far,1024}}) {
        PlayerMotion motion(edge);
        motion.update(forward,256,level,camera);
        require(motion.pose().x==edge.x && motion.pose().y==edge.y,"map edge");
    }
}
void displacement_test(const Level& level,const CameraProjection& camera) {
    const CameraPose start{64u<<16,64u<<16,0};
    MotionInput f;
    f.forward=true;
    PlayerMotion m(start);
    m.update(f,0,level,camera);
    require(m.pose().x==start.x+1024 && m.pose().y==start.y,"zero-tick moving update");
    PlayerMotion turning(start);
    MotionInput combined=f;
    combined.turnLeft=true;
    turning.update(combined,256,level,camera);
    require(turning.pose().heading==1024 && turning.pose().x==start.x &&
          turning.pose().y>start.y,"translation uses the updated heading");
    PlayerMotion mixed(start);
    f.strafe=f.turnLeft=true;
    mixed.update(f,16,level,camera);
    const int steps=1+(table(level,64,64)/8*16)/16384;
    require(mixed.pose().x==start.x+steps*1024 && mixed.pose().y==start.y+5*1024 &&
          mixed.pose().heading==0,"independent axial budgets");
    PlayerMotion oblique({start.x,start.y,256});
    MotionInput lateral;
    lateral.strafe=lateral.turnLeft=true;
    // At 22.5 degrees tan(H) is about 0.414. Y-major strafe requests
    // the negative X axis on the second and fourth single-step dispatch.
    for (int i=1;i<=4;++i) {
        oblique.update(lateral,0,level,camera);
        require(oblique.pose().y==start.y+i*1024 && oblique.pose().x==start.x-(i/2)*1024,
              "oblique error carry");
    }
    lateral.turnLeft=false;
    lateral.turnRight=true;
    oblique.update(lateral,0,level,camera);
    oblique.update(lateral,0,level,camera);
    require(oblique.pose().x==start.x-2*1024 && oblique.pose().y==start.y+2*1024,
          "reversal preserves phase");
}
}

int main(int argc,char** argv) try {
    if (argc<2) return 2;
    const std::string_view mode=argv[1];
    if (mode=="time") { time_test(); return 0; }
    if (argc!=3) return 2;
    const std::filesystem::path dir=argv[2];
    woe::RscArchive archive(dir/"WOE.RSC");
    woe::TextureLibrary library(dir/"WOE.LIB");
    const auto level=woe::Level::load(archive,0,library.size());
    const auto camera=woe::CameraProjection::load(archive);
    if (mode=="acceleration") acceleration_test(level,camera);
    else if (mode=="collision") collision_test(level,camera);
    else if (mode=="rotation") rotation_test(level,camera);
    else if (mode=="displacement") displacement_test(level,camera);
    else return 2;
    return 0;
} catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
