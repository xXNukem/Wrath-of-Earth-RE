#include "test_check.h"
#include "world/actor_decision.h"
#include "resources/actor_catalog.h"
#include "resources/game_random.h"
#include "resources/rsc_archive.h"
#include "level_fixture.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using namespace woe;
using level_fixture::Bytes;
using woe_test::require;
using level_fixture::center;

void subducator(Level& world, const ActorCatalog& catalog,const std::filesystem::path& path) {
    auto live=world;
    const auto& measured=live.actor(54);
    const auto initial=measured.raw;
    GameRandom general(path), heading(path,RandomTable::actorHeading);
    ActorStep step{center(60,93),1,1,false,catalog,general,heading};
    live.update_actor(54,step);
    require(measured.raw==initial && !general.position() && !heading.position(),"005 beyond 32 cells");
    step.player=center(14,93);
    live.update_actor(54,step);
    require(measured.state()==3 && !measured.group() && !measured.action_timer(),"005 clear sight");
    for (unsigned phase=1;phase<=4;++phase) {
        live.accrue_animation_ticks(30);
        live.sample_animations(step.player);
        require(measured.group()==phase,"DOS attack gate before decision");
        const auto decision=live.update_actor(54,step);
        require((decision.attack==ActorAttack::projectileAtPlayer)==(phase==2),"005 action frame");
        if (phase==2) {
            require(measured.action_timer()==3 && live.update_actor(54,step).attack==ActorAttack::none,
                    "Repeated attack phase");
        }
    }
    require(measured.state()==2 && !measured.group() && measured.x()==0xb80c0 && measured.y()==0x5d7f40 &&
            measured.action_timer()==382 && measured.direction_timer()==692 && measured.orientation()==5 &&
            general.position()==1 && heading.position()==2,"005 end of attack and both cursor positions");

    auto actor=world.actor(54);
    auto decoded=world.decoded();
    decoded[0x20080+12+256*93]=0x80;
    auto blocked=level_fixture::load_fixture(decoded,0x1000000,{},"im024c-wall.rsc",5);
    actor.raw=initial;
    step.ticks=4;
    require(decide_actor(actor,blocked,step).move && actor.state()==2 &&
            actor.action_timer()==361 && actor.direction_timer()==266 && actor.orientation()==6 &&
            general.position()==2 && heading.position()==4,"005 wall and re-entry in same dispatch");
    auto axial=world.actor(54);
    step.player=center(12,93);
    decide_actor(axial,blocked,step);
    require(axial.state()==3,"Axial sight excludes its normalized final cell");
    auto diagonal=world.actor(54);
    step.player=center(13,94);
    decide_actor(diagonal,blocked,step);
    require(diagonal.state()==2,"Oblique sight probes the major axis before the tie step");
    step.player=center(14,93);
    actor.set_action_timer(4);
    decide_actor(actor,world,step);
    require(actor.state()==2 && actor.action_timer()==0,"Exact PIT equality must not borrow");
    decide_actor(actor,world,step);
    require(actor.state()==3 && actor.group()==0 && actor.x()==0xb8000 && actor.y()==0x5d8000,
            "005 restored sight without displacement");

    actor.raw=initial;
    actor.raw[15]=2;
    step.ecm=true;
    const auto g=general.position(), h=heading.position();
    decide_actor(actor,world,step);
    require(actor.state()==2 && !actor.action_timer() && general.position()==g+1 &&
            heading.position()==h+1,"ECM blocks ordinary sight and selects a random heading");
}

void contact_and_facing(Level& world,const ActorCatalog& catalog,const std::filesystem::path& path) {
    GameRandom general(path), heading(path,RandomTable::actorHeading);
    for (int i=0;i<2;++i) general.next();
    for (int i=0;i<4;++i) heading.next();
    ActorStep step{center(100,11),4,1,false,catalog,general,heading};
    auto live=world;
    const auto& rad=live.actor(17);
    require(live.update_actor(17,step).move && rad.state()==2 && rad.orientation()==6 &&
            rad.x()==0x5f8300 && rad.direction_timer()==1 && general.position()==3 && heading.position()==4,
            "000 Rad-out pursuit");
    auto clockSample=live;
    const auto& sentry=clockSample.actor(15);
    const auto& walker=clockSample.actor(17);
    constexpr unsigned elapsed[]{59,1,60,60,60};
    constexpr unsigned idle[]{1,2,3,0,1}, walking[]{0,1,2,3,0};
    for (unsigned i=0;i<5;++i) {
        clockSample.accrue_animation_ticks(elapsed[i]);
        clockSample.sample_animations(step.player);
        require(sentry.group()==idle[i] && walker.group()==walking[i],"DOS idle and pursuit phases");
    }
    step.player=center(95,11);
    live.update_actor(17,step);
    require(rad.state()==3 && rad.orientation()==3 && general.position()==4 && heading.position()==4,
            "000 Rad-out contact activation");
    live.accrue_animation_ticks(30);
    live.sample_animations(step.player);
    auto lostContact=live;
    std::vector<AttackHit> contacts;
    auto receive=[&](const AttackHit& hit){ contacts.push_back(hit); };
    live.onAttackHit=receive;
    lostContact.onAttackHit=receive;
    require(live.update_actor(17,step).attack==ActorAttack::contactWithPlayer &&
            live.update_actor(17,step).attack==ActorAttack::none &&
            live.projectiles.records().empty() && contacts.size()==1,"Single contact on DOS phase one");
    const auto& hit=contacts.front();
    require(hit.kind==AttackHitKind::contact && hit.owner==17 && !hit.victim && hit.attack==3 &&
            hit.x==step.player.x && hit.y==step.player.y && general.position()==4 && heading.position()==4,
            "000 F0ACh contact arguments and cursors at handoff");
    step.player=center(100,11);
    require(lostContact.update_actor(17,step).attack==ActorAttack::none && contacts.size()==1,
            "Contact lost before attack phase");

    for (int sign:{1,-1}) {
        auto observer=world.actor(15);
        observer.raw[16]|=4;
        step.player=center(64+sign*2,75+sign);
        decide_actor(observer,world,step);
        require((observer.state()==3 || observer.action_timer()!=0)==(sign==1),
                "Sentry-1 directional gate (E3CA/E3E3)");
    }
    std::array<std::uint8_t,1024> rolls{};
    rolls[1]=10;
    GameRandom low(rolls,0);
    rolls[1]=11;
    GameRandom high(rolls,0);
    for (auto* random:{&low,&high}) {
        auto dormant=world.actor(15);
        ActorStep far{center(0,0),4,1,false,catalog,*random,heading};
        decide_actor(dormant,world,far);
    }
    require(low.position()==2 && high.position()==1,"F340h consumes its second byte only at 10 or below");
    auto ally=world.actor(13);
    step.player=center(ally.cell_x()+2,ally.cell_y());
    require(decide_actor(ally,world,step).move && ally.state()==1,"Allied actor remains active");
    step.player=center(ally.cell_x(),ally.cell_y());
    decide_actor(ally,world,step);
    require(ally.state()==0 && !ally.group(),"Allied encounter at player");

    auto patrol = world.actor(13);
    patrol.raw[15] = 1;
    patrol.set_position(std::numeric_limits<std::int32_t>::min(), patrol.y());
    decide_actor(patrol,world,step);
    require(patrol.x() == std::numeric_limits<std::int32_t>::min(), "Only the fractional word tests centering");
}

Level pair_fixture(const Level& world, const Bytes& script, std::uint8_t firstState,
                   std::array<std::uint8_t,2> flags={}) {
    std::vector<EntitySpriteInstance> actors(2, world.actor(54));
    ++actors[1].raw[2];
    for (std::size_t i = 0; i < actors.size(); ++i) {
        actors[i].raw[15] = firstState;
        actors[i].raw[16] = flags[i];
    }
    const auto decoded = level_fixture::with_actors(world, actors);
    return level_fixture::load_fixture(decoded,0x1000000,level_fixture::scenario_tail(script),"im024c-pair.rsc",5);
}

void dispatch_order(const Level& world,const ActorCatalog& catalog,const std::filesystem::path& path) {
    Bytes script(0x18);
    script[0x0c]=0x18;
    script.insert(script.end(),{0x19,0,0,0,14,0,93,0x16,0,0,0,1,4});
    auto pair=pair_fixture(world,script,3);
    auto listeners=pair_fixture(world,script,0,{4,12});
    listeners.alert_actors(center(44,0));
    require(listeners.actor(0).flags()==4 && listeners.actor(1).flags()==12,
            "Shot outside both coordinate bands leaves detection unchanged");
    listeners.alert_actors(center(43,0));
    require(listeners.actor(0).flags()==0 && listeners.actor(1).flags()==12,
            "Shot at X boundary alerts despite distant Y, except for bit 08h");
    GameRandom general(path), heading(path,RandomTable::actorHeading);
    ActorStep step{center(14,93),1,1,false,catalog,general,heading};
    for (unsigned phase=0;phase<4;++phase) {
        pair.accrue_animation_ticks(30);
        pair.sample_animations(step.player);
        pair.update_actors(step);
    }
    require(pair.actor(0).action_timer()==382 && pair.actor(1).action_timer()==364 &&
            pair.actor(0).direction_timer()==692 && pair.actor(1).direction_timer()==266 &&
            general.position()==2 && heading.position()==4,"Record-order RNG assignment");
    const auto pos=pair.actor(0).x(), y=pair.actor(0).y();
    const auto& actor=pair.actor(0);
    pair.item_event(ScriptEvent::pickup,0,step.player);
    require(&actor==&pair.actor(0) && actor.allied() && actor.cell_x()==14 &&
            !pair.occupied(pos,y) && pair.occupied(actor.x(),y),"Script reposition, occupancy and affiliation");
    script.back()=0xfe;
    auto invalid=pair_fixture(world,script,0);
    const auto restored=invalid.actor(0);
    try { invalid.item_event(ScriptEvent::pickup,0,step.player); throw std::logic_error("Invalid script accepted"); }
    catch (const std::runtime_error&) {}
    require(!invalid.actor(0).allied() && invalid.actor(0).raw==restored.raw && invalid.occupied(restored.x(),restored.y()) &&
            !invalid.occupied(14*65536+32768,y),"Rolled-back relocation");
}
}

int main(int argc,char** argv) {
    if (argc!=2) return 2;
    const std::filesystem::path dir=argv[1], path=dir/"WOE.RSC";
    auto catalog=ActorCatalog::load(dir/"WOE.EXE");
    // The DOS comparison at FS:5891h admits exactly these seven A9 high nibbles.
    for (unsigned kind=0;kind<16;++kind)
        require(catalog.admits_sight(kind<<4)==(kind<8 && kind!=2),"A9 visibility table");
    RscArchive rsc(path);
    const auto size=std::filesystem::file_size(dir/"WOE.LIB");
    auto level5=Level::load(rsc,5,size);
    subducator(level5,catalog,path);
    dispatch_order(level5,catalog,path);
    auto level0=Level::load(rsc,0,size);
    contact_and_facing(level0,catalog,path);

    auto level2=Level::load(rsc,2,size);
    const auto& stationary=level2.actor(21);
    GameRandom g(path), h(path,RandomTable::actorHeading);
    ActorStep step{center(stationary.cell_x(),stationary.cell_y()),4,1,false,catalog,g,h};
    level2.update_actors(step);
    require(stationary.allied() && stationary.state()==0,"002 initial allegiance");
    level2.item_event(ScriptEvent::pickup,11,step.player);
    level2.update_actors(step);
    require(!stationary.allied() && stationary.state()==3,"002 scenario enables player acquisition");
}
