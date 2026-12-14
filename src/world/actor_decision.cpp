#include "world/actor_decision.h"
#include "world/level.h"
#include "resources/actor_catalog.h"
#include "resources/dos_data.h"
#include "resources/sound.h"
#include "resources/game_random.h"
#include <vortex/core/geometry/grid_contact.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <utility>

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
    const auto sample=axial ? vortex::AxisSample::before : vortex::AxisSample::after;
    const bool clear=vortex::traceGridCells(x,y,endX,endY,sample,[&](int cx,int cy) {
        return unsigned(cx)<128 && unsigned(cy)<128 &&
               step.catalog.admits_sight(level.attribute(cx,cy,9)); // FS:5891h
    });
    return clear ? Sight::clear : Sight::blocked;
}

class ActorUpdate {
public:
    ActorUpdate(EntitySpriteInstance& source, Level& level, const ActorStep& input, std::optional<unsigned> ordinal)
        : actor(source), world(level), step(input), owner(ordinal),
          profile(input.catalog.profile(level.number(), source.base())),
          dx(std::int64_t(source.x()) - input.player.x), dy(std::int64_t(source.y()) - input.player.y) {}

    ActorDecision run() {
        if (actor.dispatch() & 8) {
            if (!resume_from_door()) return decision;
            // EDD8h resumes inside states 1 and 2, bypassing their entry rolls.
            if (actor.dispatch()==active) { patrol(false); return decision; }
            if (actor.dispatch()==pursuit) { pursue(false); return decision; }
        }
        switch (actor.dispatch()) {
        case idle:
            if (!actor.movement_repeats()) profile_roll();
            if ((actor.flags()&0xc0)==0xc0) break;
            if (actor.attack_selector()<0x80 && !near(0x200000)) break;
            if (actor.flags()&0x40) {
                if (actor.attack_selector()<0x80 && (actor.flags()&4) &&
                    !step.catalog.detects(actor.orientation(),sector(true))) break;
                // E3D3: stationary observers jump directly to the sight test.
                if (actor.movement_repeats()) actor.raw[15]=pursuit;
                pursue(actor.movement_repeats()!=0);
                break;
            }
            actor.raw[15]=active;
            [[fallthrough]];
        case active:
            profile_roll();
            if (actor.allied() || !near(0x200000)) {
                patrol(true);
                break;
            }
            actor.raw[15]=pursuit;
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
    EntitySpriteInstance& actor;
    Level& world;
    const ActorStep& step;
    const std::optional<unsigned> owner;
    const ActorProfile& profile;
    const std::int64_t dx,dy;
    ActorDecision decision;

    bool near(int distance) const { return std::abs(dx)<=distance && std::abs(dy)<=distance; }

    // SUB on a 16-bit timer wraps before the branch. Equality clears the
    // timer and only a borrow triggers a new decision.
    bool direction_expired() {
        const auto timer = actor.direction_timer();
        actor.set_direction_timer(static_cast<std::uint16_t>(timer - step.ticks));
        return timer < step.ticks;
    }

    bool resume_from_door() {
        if (direction_expired()) {
            set_phase_zero(idle);
            actor.set_direction_timer(1);
            blocked_actor(actor, step);
            return false;
        }
        const auto panel = actor.door_link() / PanelInstance::stride;
        if (world.doors.state(panel) != 0x20u) return false;
        actor.raw[15] &= 7;
        actor.raw[17] = 0;
        return true;
    }

    void patrol(bool maintainDoor) {
        if (maintainDoor) world.doors.maintain_actor_link(actor,true,world);
        const auto centered = [](std::int32_t coordinate) {
            const auto fraction = static_cast<std::uint16_t>(coordinate);
            return fraction >= 0x7000 && fraction < 0x9000;
        };
        if (centered(actor.x()) && centered(actor.y())) {
            const unsigned signal=world.attribute(actor.cell_x(),actor.cell_y(),9)&15;
            if (signal>=1 && signal<=8 && signal-1!=actor.orientation()) {
                actor.raw[18]=signal-1;
                actor.set_position((actor.cell_x()<<16)+0x8000,(actor.cell_y()<<16)+0x8000);
            }
        }
        // E574h compares the coordinates sampled before snapping to the cell centre.
        if (near(0x9999)) set_phase_zero(idle);
        else decision.move=actor.movement_repeats()!=0;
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
        unsigned offset = 7;
        if (!profile.raw[11]) {
            if (step.gameplay.next() > 10) return;
            offset += step.gameplay.next() & 2;
        } else if (!world.timed_actor_sound()) return;
        world.play_at({dos_data::word(profile.raw, offset), 0x1e}, actor.cell_x(), actor.cell_y(), step.player);
    }

    void set_phase_zero(Dispatch state) {
        actor.raw[15]=state;
        actor.raw[17]=0;
    }

    std::uint16_t retry_delay() {
        return static_cast<std::uint16_t>(1 + ((512u + step.gameplay.next()) >> (step.difficulty & 31)));
    }

    void start_attack() {
        set_phase_zero(attacking);
        actor.set_action_timer(0);
    }

    static std::uint8_t orientation(unsigned angle, bool reverse) {
        const auto direction = ((angle + 0xd0) & 255) >> 5;
        return static_cast<std::uint8_t>((direction + (reverse ? 4 : 0)) & 7);
    }

    void turn(bool contact) {
        if (step.ecm) actor.raw[18]=step.gameplay.next()&7;
        else {
            unsigned angle=step.catalog.bearing(sector());
            if (!contact) angle+=step.heading.next();
            actor.raw[18] = orientation(angle, (actor.flags() & 0x10) != 0);
        }
        actor.set_direction_timer(contact ? 1 : 256+2*step.heading.next());
    }

    void pursue(bool pollProfile) {
        const bool contact = (actor.flags() & 0x20) != 0;
        // EA95h and EC77h can re-enter E630h in the same dispatch.
        unsigned reentries = 0;
        for (;;) {
            if (pollProfile) {
                profile_roll();
                world.doors.maintain_actor_link(actor, true, world);
            }
            if (contact) {
                // The upper edges of this distance test are exclusive.
                if (dx >= -0x300000 && dx < 0x300000 && dy >= -0x300000 && dy < 0x300000) break;
                set_phase_zero(idle);
                world.doors.maintain_actor_link(actor, false, world);
                return;
            }
            if (step.ecm) break;
            const auto timer = actor.action_timer();
            actor.set_action_timer(static_cast<std::uint16_t>(timer - step.ticks));
            if (timer >= step.ticks) break;

            switch (sight_line(world, actor, step)) {
            case Sight::outside:
                set_phase_zero(idle);
                actor.set_action_timer(1);
                world.doors.maintain_actor_link(actor, false, world);
                return;
            case Sight::clear:
                start_attack();
                return;
            case Sight::blocked:
                actor.set_action_timer(retry_delay());
                actor.raw[15] = actor.movement_repeats() ? pursuit : idle;
                if (!actor.movement_repeats()) return;
                // Only the 1024-position gameplay cursor can change before
                // re-entry. A full cycle without progress would loop forever.
                if (++reentries > 1024) throw std::runtime_error("Actor retry cycle cannot expire this PIT step");
                pollProfile = true;
                break;
            }
        }

        if (!actor.movement_repeats()) return;
        if (direction_expired()) turn(contact);
        if (near(0x9999)) {
            if (contact) {
                start_attack();
                return;
            }
            actor.raw[18] = orientation(step.catalog.bearing(sector()), true);
            actor.set_direction_timer(256 + 2 * step.heading.next());
        }
        decision.move = true;
    }

    void strike() {
        if (!(actor.flags() & 0x20)) {
            decision.attack = ActorAttack::projectileAtPlayer;
            const auto selector = actor.attack_selector();
            if (owner && world.projectiles.fire_actor(*owner, actor, step.catalog.projectile(selector), step.player))
                world.play_at(Sound::gun(selector & 63), actor.cell_x(), actor.cell_y(), step.player);
            return;
        }
        if (dx < -0xe665 || dx > 0xe666 || dy < -0xe665 || dy > 0xe666) return;
        decision.attack = ActorAttack::contactWithPlayer;
        if (!owner) return;
        const auto argument = step.catalog.contact_argument(profile.contact_class());
        world.report_hit({AttackHitKind::contact, owner, {}, argument, step.player.x, step.player.y},
                         step.catalog.projectile(argument).power, step.hitPlayer);
    }

    void attack_phase() {
        world.doors.maintain_actor_link(actor,false,world);
        std::uint16_t marks = actor.action_timer();
        if (actor.group()==profile.raw[3]) marks|=1;
        const bool firstStrike = actor.group() == profile.action_frame() && !(marks & 2);
        if (firstStrike) marks |= 2;
        actor.set_action_timer(marks);
        if (firstStrike) strike();
        if (actor.group()==actor.raw[0x0a]) {
            set_phase_zero(actor.movement_repeats() ? pursuit : idle);
            actor.set_action_timer(retry_delay());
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
