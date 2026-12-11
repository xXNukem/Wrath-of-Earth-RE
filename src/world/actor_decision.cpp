#include "world/actor_decision.h"
#include "world/level.h"
#include "resources/actor_catalog.h"
#include "resources/game_random.h"
#include <vortex/core/geometry/incremental_line.h>
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace woe {
namespace {
// Values of byte +0Fh in the live DOS record.
enum Dispatch : unsigned { idle=0, active=1, pursuit=2, attacking=3 };
enum class Sight { outside, blocked, clear };

Sight sight_line(const Level& level, const EntitySpriteInstance& actor, const ActorStep& step) {
    const auto player=step.player;
    int x=actor.cell_x(), y=actor.cell_y(), endX=player.x>>16, endY=player.y>>16;
    if (endX<x || (endX==x && endY<y)) {
        std::swap(x,endX);
        std::swap(y,endY);
    }
    const int dx=endX-x, dy=endY-y;
    const int length=std::max(dx,std::abs(dy));
    if (length>=48) return Sight::outside;
    const bool axial=!dx || !dy;
    const auto transparent=[&] {
        if (unsigned(x)>=128 || unsigned(y)>=128) return false;
        return step.catalog.admits_sight(level.attribute(x,y,9)); // FS:5891h
    };
    vortex::IncrementalLine line(dx,dy);
    for (int i=0;i<length;++i) {
        if (!line.advance([&](bool vertical,int sign) {
                // EA32/EA57 sample before stepping. Oblique rays probe after each axis.
                if (axial && !transparent()) return false;
                (vertical ? y : x)+=sign;
                return axial || transparent();
            })) return Sight::blocked;
    }
    return Sight::clear;
}

class ActorUpdate {
public:
    ActorUpdate(EntitySpriteInstance& actor, Level& level, const ActorStep& step,std::optional<unsigned> ordinal)
        : a(actor), world(level), s(step), owner(ordinal), profile(s.catalog.profile(level.number(),actor.base())),
          dx(std::int64_t(actor.x())-step.player.x), dy(std::int64_t(actor.y())-step.player.y) {}

    ActorDecision run() {
        if (a.dispatch()&8) {
            const auto time=a.direction_timer();
            a.set_direction_timer(time-s.ticks);
            if (time<s.ticks) {
                a.raw[15]=a.raw[17]=0;
                a.set_direction_timer(1);
                blocked_actor(a,s);
                return decision;
            }
            if (world.doors.state(a.door_link()/9)!=0x20u) return decision;
            a.raw[15]&=7;
            a.raw[17]=0;
            // EDD8h resumes inside states 1 and 2, bypassing their entry rolls.
            if (a.dispatch()==active) { patrol(false); return decision; }
            if (a.dispatch()==pursuit) { pursue(false); return decision; }
        }
        switch (a.dispatch()) {
        case idle:
            if (!a.movement_repeats()) profile_roll();
            if ((a.flags()&0xc0)==0xc0) break;
            if (a.attack_selector()<0x80 && !near(0x200000)) break;
            if (a.flags()&0x40) {
                if (a.attack_selector()<0x80 && (a.flags()&4) &&
                    !s.catalog.detects(a.orientation(),sector(true))) break;
                // E3D3: stationary observers jump directly to the sight test.
                if (a.movement_repeats()) a.raw[15]=pursuit;
                pursue(a.movement_repeats()!=0);
                break;
            }
            a.raw[15]=active;
            [[fallthrough]];
        case active:
            profile_roll();
            if (a.allied() || !near(0x200000)) {
                patrol(true);
                break;
            }
            a.raw[15]=pursuit;
            [[fallthrough]];
        case pursuit:
            pursue(true);
            break;
        case attacking:
            attack_phase();
            break;
        }
        return decision;
    }

private:
    EntitySpriteInstance& a;
    Level& world;
    const ActorStep& s;
    const std::optional<unsigned> owner;
    const ActorProfile& profile;
    const std::int64_t dx,dy;
    ActorDecision decision;

    bool near(int distance) const { return std::abs(dx)<=distance && std::abs(dy)<=distance; }

    void patrol(bool maintainDoor) {
        if (maintainDoor) world.doors.maintain_actor_link(a,true,world);
        const auto centered=[](int coordinate) { return std::uint16_t(coordinate-0x7000)<0x2000; };
        if (centered(a.x()) && centered(a.y())) {
            const unsigned signal=world.attribute(a.cell_x(),a.cell_y(),9)&15;
            if (signal>=1 && signal<=8 && signal-1!=a.orientation()) {
                a.raw[18]=signal-1;
                a.set_position((a.cell_x()<<16)+0x8000,(a.cell_y()<<16)+0x8000);
            }
        }
        // E574h compares the coordinates sampled before snapping to the cell centre.
        if (near(0x9999)) set_phase_zero(idle);
        else decision.move=a.movement_repeats()!=0;
    }

    unsigned sector(bool visualGate=false) const {
        unsigned result=6;
        if (dx<0) result^=2;
        if (dy<0) result^=4;
        auto yMagnitude=std::uint32_t(std::abs(dy));
        // E3A5 negates SI alone. Other sector calculations negate all of ESI.
        if (visualGate && dy<0) yMagnitude=(std::uint32_t(dy)&0xffff0000) | (yMagnitude&0xffff);
        return result | (std::abs(dx)<=yMagnitude);
    }

    void profile_roll() {
        // F340h consumes the shared cursor even when its presentation is silent.
        if (!profile.raw[11] && s.gameplay.next()<=10) s.gameplay.next();
    }

    void set_phase_zero(Dispatch state) {
        a.raw[15]=state;
        a.raw[17]=0;
    }

    unsigned retry() {
        return 1+((512u+s.gameplay.next())>>(s.difficulty&31));
    }

    void start_attack() {
        set_phase_zero(attacking);
        a.set_action_timer(0);
    }

    void turn(bool contact) {
        if (s.ecm) a.raw[18]=s.gameplay.next()&7;
        else {
            unsigned angle=s.catalog.bearing(sector());
            if (!contact) angle+=s.heading.next();
            a.raw[18]=((((angle+0xd0)&255)>>5) + ((a.flags()&0x10) ? 4 : 0))&7;
        }
        a.set_direction_timer(contact ? 1 : 256+2*s.heading.next());
    }

    void pursue(bool pollProfile) {
        const bool contact=(a.flags()&0x20)!=0;
        // EA95h and EC77h can re-enter E630h in the same dispatch.
        unsigned reentries=0;
        for (;;) {
            if (pollProfile) {
                profile_roll();
                world.doors.maintain_actor_link(a,true,world);
            }
            if (contact) {
                if (dx < -0x300000 || dx>=0x300000 || dy < -0x300000 || dy>=0x300000) {
                    set_phase_zero(idle);
                    world.doors.maintain_actor_link(a,false,world);
                    return;
                }
            } else if (!s.ecm) {
                const auto timer=a.action_timer();
                a.set_action_timer(timer-s.ticks);
                if (timer<s.ticks) {
                    switch (sight_line(world,a,s)) {
                    case Sight::outside:
                        set_phase_zero(idle);
                        a.set_action_timer(1);
                        world.doors.maintain_actor_link(a,false,world);
                        return;
                    case Sight::clear:
                        start_attack();
                        return;
                    case Sight::blocked:
                        a.set_action_timer(retry());
                        a.raw[15]=a.movement_repeats() ? pursuit : idle;
                        if (!a.movement_repeats()) return;
                        // Only the 1024-position gameplay cursor can change before
                        // re-entry. A full cycle without progress would loop forever.
                        if (++reentries>1024) throw std::runtime_error("Actor retry cycle cannot expire this PIT step");
                        pollProfile=true;
                        continue;
                    }
                }
            }
            break;
        }
        if (!a.movement_repeats()) return;
        const auto timer=a.direction_timer();
        a.set_direction_timer(timer-s.ticks);
        if (timer<s.ticks) turn(contact);
        if (near(0x9999)) {
            if (contact) { start_attack(); return; }
            a.raw[18]=((((s.catalog.bearing(sector())+0xd0)&255)>>5)+4)&7;
            a.set_direction_timer(256+2*s.heading.next());
        }
        decision.move=true;
    }

    void attack_phase() {
        world.doors.maintain_actor_link(a,false,world);
        unsigned marks=a.action_timer();
        if (a.group()==profile.raw[3]) marks|=1;
        const bool strike=a.group()==profile.action_frame() && !(marks&2);
        if (strike) marks|=2;
        a.set_action_timer(marks);
        if (strike) {
            if (!(a.flags()&0x20)) {
                decision.attack=ActorAttack::projectileAtPlayer;
                if (owner) world.projectiles.fire_actor(*owner,a,s.catalog.projectile(a.attack_selector()),s.player);
            } else if (dx>=-0xe665 && dx<=0xe666 && dy>=-0xe665 && dy<=0xe666) {
                decision.attack=ActorAttack::contactWithPlayer;
                if (owner) {
                    const auto argument=s.catalog.contact_argument(profile.contact_class());
                    world.report_hit({AttackHitKind::contact,owner,{},argument,s.player.x,s.player.y},
                                     s.catalog.projectile(argument).power,s.hitPlayer);
                }
            }
        }
        if (a.group()==a.raw[0x0a]) {
            set_phase_zero(a.movement_repeats() ? pursuit : idle);
            a.set_action_timer(retry());
            pursue(true);
        }
    }
};
}

ActorDecision decide_actor(EntitySpriteInstance& actor,Level& level,const ActorStep& step,std::optional<unsigned> ordinal) {
    return ActorUpdate(actor,level,step,ordinal).run();
}

void blocked_actor(EntitySpriteInstance& actor,const ActorStep& step) {
    if (actor.flags()&0x20) {
        actor.raw[18]=(actor.orientation()+(step.gameplay.next()&2)-1)&7;
        actor.set_direction_timer(256);
    } else if (actor.flags()&0x40) {
        actor.set_direction_timer(1);
    } else {
        actor.raw[18]=(actor.orientation()+4)&7;
    }
}

void Level::alert_actors(CameraPose player) {
    // 33D3h: a shot clears directional detection in either coordinate band.
    for (auto& a : instances_.entities) {
        if (a.dispatch()>=4 || (a.flags()&8)) continue;
        if (std::abs(std::int64_t(a.x())-player.x)<=0x200000 ||
            std::abs(std::int64_t(a.y())-player.y)<=0x200000)
            a.raw[16]&=0xf3;
    }
}
}
