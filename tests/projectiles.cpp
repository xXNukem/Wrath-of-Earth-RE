#include "test_check.h"
#include "test_video.h"
#include "play_fixture.h"
#include "app/play_level.h"
#include "world/actor_decision.h"
#include "app/campaign_replay.h"
#include "player/collision.h"
#include "resources/sound.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;

void mentor_death(const std::filesystem::path& dir,[[maybe_unused]] bool metal) {
    std::vector<Sound> heard;
    PlaySession session(dir);
    Helmet helmet(dir,Viewport(1));
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(helmet);
#endif
    PlayLevel play(dir,0,{},1,1,session,helmet.shared_bank());
    play.simulation.attach_audio([&](Sound sound) { heard.push_back(sound); });
    auto& world=play.assets.level;
    const auto& mentor=world.actor(0);
    const CameraPose eye{0x588000,0x0b8000,0x400};
    const CameraPose origin{unsigned(mentor.x()-0x7800),unsigned(mentor.y()),0};
    const ActorStep step{eye,4,1,false,play.assets.actors,session.random,session.actorHeadingRandom};
    auto& shots=world.projectiles;
    world.initialize_script(eye);
    world.take_reposition();
    auto& ground=world.ground_objects();
    require(ground.size()==109 && mentor.vitality()==30,"000 Mentor baseline");
    auto shooter=world.actor(17);
    shooter.set_position(origin.x,origin.y);
    const CameraPose aim{origin.x+0x20000,origin.y,0};
    require(shots.fire_actor(17,shooter,play.assets.actors.projectile(7),aim),"BFh launch");
    shots.advance(world,2,aim);
    require(mentor.vitality()==24 && mentor.flags()==0x41 && mentor.attack_selector()==0x8a &&
            mentor.dispatch()==0 && ground.size()==109,"Mentor survives and changes detection");
    session.weapons.collect_ammo(play.assets.items.items[2]);
    session.weapons.select(4);
    require(shots.fire(session.weapons,session.player,session.random,play.assets.camera,origin,{}),"BCh launch");
    shots.advance(world,2,origin);
    require(heard.size()==2 && heard.front().key==sound_key('E','3') &&
            heard.back().key==sound_key('R','7'), "Surviving impact followed by Mentor death cue");
    require(mentor.vitality()==0 && ground.size()==110 &&
            ground.back().raw==std::array<std::uint8_t,3>{4,88,13},"Immediate Mentor drop");
    const auto cursor=session.random.position(), heading=session.actorHeadingRandom.position();
#ifdef WOE_GPU
    if (gpu) play.scene.initialize_gpu(gpu->device.get());
#endif
    std::vector<std::uint32_t> previous;
    for (unsigned phase=0;phase<=7;++phase) {
        const bool blocking=phase<7;
        require(mentor.state()==(blocking ? 4 : 5) && mentor.group()==(blocking ? phase : 0) &&
                mentor.current_frames().first+mentor.group()==45+phase &&
                world.occupied(mentor.x(),mentor.y())==blocking &&
                !world.projectile_occupant(mentor.x(),mentor.y(),{}),"Mentor frame, occupancy and eligibility");
        auto pixels=play.scene.render(eye).pixels;
        require(previous!=pixels,"Successive Mentor sprites visible from the corridor");
#ifdef WOE_GPU
        if (gpu) {
            play.scene.render_gpu(gpu->world.colorTarget(),eye);
            gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,pixels);
        }
#endif
        previous=std::move(pixels);
        world.accrue_animation_ticks(29);
        world.sample_animations(eye);
        const auto decision=world.update_actor(0,step);
        require(!decision.move && decision.attack==ActorAttack::none && mentor.group()==(blocking ? phase : 0),
                "No early animation, movement or attack");
        world.accrue_animation_ticks(1);
        world.sample_animations(eye);
        world.update_actor(0,step);
    }
    require(&world.actor(0)==&mentor && mentor.state()==5 && !mentor.group() && ground.size()==110 &&
            session.random.position()==cursor && session.actorHeadingRandom.position()==heading,
            "Stable corpse ordinal, single drop and unchanged random streams");
    session.player.health=0x8000;
    play.simulation.relocate({unsigned(mentor.x()),unsigned(mentor.y()),0},0);
    play.simulation.advance(20000000);
    require(ground.size()==109 && session.player.health==0x8000+(play.assets.items.items[4].magnitude<<8),
            "Dropped 04h uses ordinary automatic pickup and health gain");
}

void mentor_replay(const std::filesystem::path& dir) {
    PlaySession session(dir);
    Helmet helmet(dir,Viewport(1));
    PlayLevel play(dir,0,{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& world=play.assets.level;
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    std::uint64_t now=0;
    prepare_replay(campaign_replay("000-mentor"),session,sim,world,now);
    auto frame=[&] {
        now+=15620000;
        sim.advance(now);
        hud.campaign.presented();
    };
    for (unsigned i=0;i<1200 && sim.modal();++i) {
        sim.key(SDL_SCANCODE_SPACE,true);
        frame();
    }
    require(!sim.modal(),"000 Mentor briefing dismisses");
    sim.key(SDL_SCANCODE_F2,true);
    sim.key(SDL_SCANCODE_3,true);
    sim.key(SDL_SCANCODE_LCTRL,true);
    for (unsigned i=0;i<1200 && world.actor(0).state()<4;++i) frame();
    sim.key(SDL_SCANCODE_LCTRL,false);
    require(world.actor(0).state()==4 && world.ground_objects().back().id()==4,"Replay Ctrl kills Mentor");
    for (unsigned i=0;i<100 && world.actor(0).state()==4;++i) frame();
    require(world.actor(0).state()==5,"Replay shows corpse");
    const auto count=world.ground_objects().size();
    const auto health=session.player.health;
    sim.key(SDL_SCANCODE_W,true);
    for (unsigned i=0;i<180 && world.ground_objects().size()==count;++i) frame();
    sim.key(SDL_SCANCODE_W,false);
    require(world.ground_objects().size()+1==count && session.player.health>health,"Replay W collects Mentor drop");
}

void terrain_limits(Level& level) {
    const auto query = projectile_terrain(level);
    const double low = std::numeric_limits<int>::min();
    const double high = std::numeric_limits<int>::max();
    for (double x : {high, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        const auto hit = query.trace(query.context, {low, 0, 0}, {x, 0, 0});
        require(hit && hit->surface == vortex::effects::Surface::Wall, "Invalid step escaped terrain");
    }
}

void select_ready(PlaySimulation& sim, WeaponState& weapons, unsigned id) {
    weapons.advance(400);
    woe_test::tap(sim, static_cast<SDL_Scancode>(SDL_SCANCODE_1 + id));
}

void check_launches(PlayLevel& play, PlaySession& session, HudSession& hud) {
    auto& sim = play.simulation;
    auto& level = play.assets.level;
    auto& shots = level.projectiles;
    auto& weapons = session.weapons;
    const CameraPose origin{6062080,7503872,0};
    sim.relocate(origin,0);
    using woe_test::tap;
    auto trigger=[&](){tap(sim, SDL_SCANCODE_RCTRL);};
    auto charge=[&](WeaponSupply s){return weapons.charge(s,session.player);};
    tap(sim, SDL_SCANCODE_LCTRL);
    require(shots.records().empty(),"Ctrl outside attack mode");
    tap(sim, SDL_SCANCODE_F2);
    for (unsigned i=0;i<40;++i) hud.advance_instruments(4,level,origin);
    select_ready(sim, weapons, 0);
    trigger();
    const auto& records=shots.records();
    require(records.size()==1 && records.back().life==166 && records.back().firstFrame,"005 birth");
    shots.advance(level,2,sim.pose());
    require(records.back().x==6068224 && records.back().y==7503872 && records.back().life==165,"005 first DOS substep");
    trigger();
    require(records.size()==1 && weapons.reload_ticks()==120,"Reload blocks repeated Ctrl");
    for (int id:{0,2,3}) weapons.collect_ammo(play.assets.items.items[id]);
    for (int i=0;i<3;++i) weapons.collect_ammo(play.assets.items.items[3]);
    for (unsigned id = 1; id <= 4; ++id) {
        select_ready(sim, weapons, id);
        trigger();
        require(records.back().type==0x38+id && records.back().life==weapons.catalog[id].lifetime,"Straight launch type/life");
    }
    require(charge(WeaponSupply::battery)==0xf601 && charge(WeaponSupply::plasma)==0x3801 &&
            charge(WeaponSupply::rockets)==0x3001,"005 real launch costs");
    select_ready(sim, weapons, 5);
    trigger();
    require(records.size()==5 && !weapons.reload_ticks(),"No lock");
    const std::vector<SightCandidate> four{{0,128,0x50000,false},{1,96,0x40000,false},
                                          {2,160,0x30000,false},{3,112,0x20000,false}};
    sim.update_sight({four.front()});
    trigger();
    require(records.size()==6 && records.back().target==0 && charge(WeaponSupply::homing)==0xf000,"005 single lock");
    shots.advance(level,2,sim.pose());
    require(records.back().x==6055936 && records.back().y==7497728 && records.back().life==1665,"005 guided DOS substep");
    select_ready(sim, weapons, 6);
    sim.update_sight(four);
    trigger();
    require(records.size()==10 && charge(WeaponSupply::homing)==0xb004,"Four individual DOS debits");
    for (unsigned i=0;i<4;++i) require(records[6+i].target==i,"Four original 005 instances, insertion order");
    WeaponSight plasma;
    plasma.update(3,2,{four[1]},false);
    require(plasma.column==96 && plasma.locks[0] && plasma.locks[0]->entity==1,"Plasma tracks before launch");
    Projectiles plasmaFlight;
    weapons.advance(400);
    weapons.select(3);
    plasma.update(3,2,{{1,8,0x50000,false}},false);
    plasmaFlight.fire(weapons,session.player,session.random,play.assets.camera,origin,plasma);
    plasma.update(3,2,{{2,248,0x50000,false}},false);
    plasmaFlight.advance(level,8,sim.pose());
    const auto& bolt=plasmaFlight.records().at(0);
    require(!bolt.target && !bolt.impact && bolt.x==origin.x+4*0x1800 && bolt.y>origin.y,
            "Tracking plasma retains its launch direction after the sight moves");
    WeaponSight smart;
    smart.update(6,0,{{0,100,0x28000,true},{1,128,0x11f9a,false},four[3]},true);
    require(smart.locks[0] && smart.locks[0]->entity==3 && !smart.locks[1],"Smart hostile and depth filters");

    prepare_replay(campaign_replay("005-salvo"),session,sim,level,0);
    sim.advance(20000000);
    require(sim.pose().x==0x88000 && sim.pose().y==0x5a8000,"Salvo replay survives entry script");
    select_ready(sim, weapons, 6);
    play.scene.render(sim.pose());
    sim.update_sight(play.scene.sight_candidates());
    trigger();
    require(records.size()==14 && charge(WeaponSupply::homing)==0xc003,"005 four locks from actual world projection");
}

void check_held_key(PlayLevel& play, PlaySession& session) {
    auto& sim = play.simulation;
    auto& level = play.assets.level;
    auto& weapons = session.weapons;
    play.change_level(5,nullptr);
    prepare_replay(CampaignReplay::salvo,session,sim,level,0);
    sim.advance(20000000);
    woe_test::tap(sim, SDL_SCANCODE_F2);
    select_ready(sim, weapons, 0);
    sim.key(SDL_SCANCODE_LCTRL,true);
    require(weapons.reload_ticks()==120,"Held Ctrl launches immediately");
    sim.advance(473000000);
    require(weapons.reload_ticks()==4,"Held Ctrl waits during reload");
    sim.advance(489000000);
    require(weapons.reload_ticks()==120,"Held Ctrl launches after 120 simulation ticks");
    sim.key(SDL_SCANCODE_LCTRL,false);
    sim.advance(1000000000);
    require(!weapons.reload_ticks(),"Trigger release stops automatic fire");
}

constexpr CameraPose door_pose{0x128000, 0x37f800, 0x400};

template<class Draw>
void check_actor_frames(PlayLevel& play, PlaySession& session, Projectiles& pool, Draw draw) {
    auto& level = play.assets.level;
    auto& shots = level.projectiles;
    const auto& records = shots.records();
    auto& weapons = session.weapons;
    play.change_level(5,nullptr);
    const CameraPose player{0xe8000,0x5d8000,0x800};
    const auto& shooter=level.actor(54);
    ActorStep step{player,4,1,false,play.assets.actors,session.random,session.actorHeadingRandom};
    level.update_actor(54,step);
    const auto rng=session.random.position(), headings=session.actorHeadingRandom.position();
    level.accrue_animation_ticks(30);
    level.sample_animations(player);
    level.update_actor(54,step);
    require(records.empty(),"Subducator waits for phase two");
    level.accrue_animation_ticks(30);
    level.sample_animations(player);
    level.update_actor(54,step);
    level.update_actor(54,step);
    require(records.size()==1 && records[0].owner==54 && !records[0].target &&
            records[0].type==0x3f && records[0].firstFrame && records[0].life==500 &&
            records[0].x==0xb8000 && records[0].y==0x5d8000 &&
            records[0].impactBase==114 && records[0].impactCount==6 &&
            session.random.position()==rng && session.actorHeadingRandom.position()==headings,
            "005 BFh birth, owner and random cursors");

    std::vector<AttackHit> hits;
    level.onAttackHit=[&](const AttackHit& event){ hits.push_back(event); };
    shots.advance(level,2,player);
    require(records[0].x==0xb9800 && records[0].life==499 && !records[0].impact,
            "005 BFh first substep clears its owner");
    shots.advance(level,2,player);
    require(records[0].x==0xbb000 && records[0].y==0x5d8000 && records[0].life==498,"005 second substep");
    const auto hidden=play.scene.render(player).pixels;
    shots.presented();
    require(hidden!=draw(player),"Visible BFh uses the shared level sprite pass");
    shots.advance(level,50,player);
    require(records.size()==1 && records[0].x==0xe0800 && hits.empty(),"Before player contact");
    shots.advance(level,2,player);
    require(records.empty() && hits.size()==1 && hits[0].kind==AttackHitKind::player &&
            hits[0].owner==54 && !hits[0].victim && hits[0].attack==0x3f &&
            hits[0].x==0xe2000 && hits[0].y==player.y,"005 substep 28 hits player and releases BFh");

    const auto& bf=play.assets.actors.projectile(shooter.attack_selector());
    level.place_actor(53,0xd8000,player.y);
    require(shots.fire_actor(54,shooter,bf,player),"Second actor launch");
    shots.advance(level,34,player);
    require(hits.size()==2 && hits[1].victim==53 && hits[1].owner==54 && records.empty() &&
            level.actor(53).dispatch()==4 && level.actor(53).vitality()==0xff,
            "BFh kills the five-point actor and releases the shot immediately");
    level.place_actor(55,0xc8000,player.y);
    require(shots.fire_actor(54,shooter,bf,player),"Launch at surviving actor");
    shots.advance(level,14,player);
    require(hits.size()==3 && hits[2].kind==AttackHitKind::actor && hits[2].victim==55 &&
            hits[2].owner==54 && level.actor(55).vitality()==24 && records.size()==1 && records[0].impact,
            "Intervening Subducator survives the enemy shot");
    const CameraPose side{0xb8000,0x5d8000,0};
    require(records[0].impact_frame()==114,"First BFh impact frame");
    const auto impact=draw(side);
    shots.advance(level,28,player);
    require(records[0].impact_frame()==115 && draw(side)!=impact && hits.size()==3,
            "BFh original impact sequence on an actor");

    // Change the target position after launch. Only the original CCh descriptor follows it.
    Projectiles guided,straight;
    const auto& cc=play.assets.actors.projectile(0x94);
    require(cc.projectileType==0xcc && cc.correctsCourse && !bf.correctsCourse,"00B guidance selector");
    const CameraPose offset{player.x,player.y-0x18000,0};
    guided.fire_actor(54,shooter,cc,player);
    straight.fire_actor(54,shooter,bf,player);
    guided.advance(level,2,offset);
    straight.advance(level,2,offset);
    require(guided.records().at(0).x==0xb9800 && guided.records().at(0).y==0x5d6800 &&
            straight.records().at(0).y==0x5d8000,"CCh retargets the player before substeps; BFh retains heading");
    struct Axial { unsigned x,y,afterX,afterY; };
    for (auto sample:std::array<Axial,3>{{{11,96,0xb9800,0x5d8000},{8,93,0xb8000,0x5d9800},
                                         {11,90,0xb8000,0x5d6800}}}) {
        Projectiles axial;
        const CameraPose destination{(sample.x<<16)+32768,(sample.y<<16)+32768,0};
        axial.fire_actor(54,shooter,bf,destination);
        axial.advance(level,2,destination);
        require(axial.records().at(0).x==sample.afterX && axial.records().at(0).y==sample.afterY,
                "EFBAh launch quadrant and cardinal dispatch");
    }
    require(!pool.fire_actor(54,shooter,bf,player) && pool.records().size()==256,"Shared full pool rejects enemy launch");

    auto seesSubducator=[&] {
        draw(side);
        const auto& candidates=play.scene.sight_candidates();
        return std::any_of(candidates.begin(),candidates.end(),[](const auto& c){ return c.entity==55; });
    };
    require(seesSubducator(),"Live Subducator available for acquisition");
    weapons.advance(400);
    weapons.select(4);
    weapons.collect_ammo(play.assets.items.items[2]);
    const CameraPose muzzle{unsigned(level.actor(55).x()-0x7800),unsigned(level.actor(55).y()),0};
    require(shots.fire(weapons,session.player,session.random,play.assets.camera,muzzle,{}),"BCh at Subducator");
    shots.advance(level,2,muzzle);
    require(level.actor(55).state()==4 && !seesSubducator(),"Dying Subducator excluded from acquisition");
    for (unsigned phase=0;phase<level.actor(55).state4_limit();++phase) {
        level.accrue_animation_ticks(30);
        level.sample_animations(side);
        level.update_actor(55,step);
    }
    require(level.actor(55).state()==5 && !seesSubducator(),"Corpse excluded from acquisition");

    play.change_level(0,nullptr);
    hits.clear();
    level.onAttackHit=[&](const AttackHit& hit){ hits.push_back(hit); };
    // Offset the aim by one raw X unit so the vertical path uses the oblique selector.
    const CameraPose behind{door_pose.x+1,door_pose.y+0x30000,door_pose.heading};
    level.place_actor(17,door_pose.x,door_pose.y);
    const auto& atDoor=level.actor(17);
    shots.fire_actor(17,atDoor,bf,behind);
    shots.advance(level,2,behind);
    require(hits.size()==1 && hits[0].kind==AttackHitKind::terrain && hits[0].owner==17 &&
            records.back().impact && records.back().y==door_pose.y,"Closed leaf stops enemy shot before occupancy");
    require(level.doors.use(50),"Activate leaf for enemy shot");
    for (unsigned i=0;i<7;++i) level.doors.update(30,18,55);
    shots.fire_actor(17,atDoor,bf,behind);
    shots.advance(level,2,behind);
    require(hits.size()==1 && !records.back().impact && records.back().y==door_pose.y+0x1800,
            "Same enemy shot crosses open leaf");
    level.onAttackHit={};
}

void verify(const std::filesystem::path& dir,[[maybe_unused]] bool metal) {
    std::vector<Sound> heard;
    PlaySession session(dir);
    Helmet helmet(dir,Viewport(1));
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
#endif
    PlayLevel play(dir,5,{},1,1,session,helmet.shared_bank());
    auto& sim=play.simulation;
    auto& level=play.assets.level;
    terrain_limits(level);
    auto& weapons=session.weapons;
    auto& shots=level.projectiles;
    auto& hud = woe_test::attach_hud(play, session, helmet.resources());
    sim.attach_audio([&](Sound sound) { heard.push_back(sound); });
    check_launches(play, session, hud);
    require(std::any_of(heard.begin(),heard.end(),[](Sound s) {
        return s.kind==SoundKind::speech && s.key==sound_key('1','3');
    }), "Weapon low reserve warning");
    const auto& records = shots.records();

    play.change_level(0,nullptr);
    require(shots.records().empty() && weapons.reload_ticks()==400,"Transition retires level shots only");
    auto launch=[&](CameraPose pose) {
        sim.relocate(pose,0);
        weapons.advance(400);
        weapons.select(0);
        require(shots.fire(weapons, session.player, session.random, play.assets.camera, pose, {}),
                "Missing shot before terrain check");
        shots.advance(level,2,sim.pose());
        require(!records.empty(), "Unexpected retirement during first step");
    };
    heard.clear();
    launch(door_pose);
    require(heard.size()==1 && heard.front().key==sound_key('E','0'), "Door hit after level change");
    require(records.back().impact && records.back().y==3667968 && records.back().impact_frame()==97,"000 closed leaf 50");
    const CameraPose eye{door_pose.x,door_pose.y-0x20000,door_pose.heading};
    const auto scenePixels=[&] { return play.scene.render(eye).pixels; };
    const auto initialImpact=scenePixels();
#ifdef WOE_GPU
    if (metal) {
        gpu.emplace(helmet);
        play.scene.initialize_gpu(gpu->device.get());
        play.scene.render_gpu(gpu->world.colorTarget(),eye);
        gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,initialImpact);
    }
#endif
    shots.advance(level,26,sim.pose());
    require(records.back().impact_frame()==97,"Thirteen impact substeps");
    shots.advance(level,2,sim.pose());
    require(records.back().impact_frame()==98,"Fourteenth substep changes frame");
    require(scenePixels()!=initialImpact,"Impact frames change actual world pixels");
    shots.advance(level,112,sim.pose());
    require(records.empty() && scenePixels()!=initialImpact,"Impact expires after five frames");
    launch({door_pose.x,0x37dd00,384});
    require(records.back().impact && records.back().x==door_pose.x+0x1800 && records.back().y==0x37dd00,
            "Closed door stops second axis after accepted first axis");
    shots.advance(level,128,sim.pose());
    shots.advance(level,12,sim.pose());
    require(level.doors.use(50),"000 door activation");
    for (int i=0;i<7;++i) level.doors.update(30,18,55);
    launch(door_pose);
    require(!records.back().impact && records.back().y==3674112,"000 open leaf 50");
    const auto before=scenePixels();
    shots.presented();
    const auto flight=scenePixels();
    require(before!=flight,"Flight sprite becomes visible on following presentation");
#ifdef WOE_GPU
    if (gpu) {
        play.scene.render_gpu(gpu->world.colorTarget(),eye);
        gpu->compare(gpu->world.colorTarget(),scene_width,scene_height,flight);
    }
#endif
    launch({0x7f800,0x58000,0});
    require(records.back().impact && records.back().x==522240 && records.back().y==360448,"000 wall");
    launch({0xf6800,0x18000,0});
    require(level.occupied(0xf8000,0x18000) && records.back().impact,"000 occupied entity");
    Projectiles pool;
    for (unsigned i=0;i<257;++i) {
        weapons.advance(400);
        pool.fire(weapons,session.player,session.random,play.assets.camera,door_pose,{});
    }
    require(pool.records().size()==256 && !weapons.reload_ticks(),"Full DOS pool rejects launch without cooldown");
    check_held_key(play, session);
    const auto compareEnemy = [&](CameraPose pose) {
        const auto frame = play.scene.render(pose).pixels;
#ifdef WOE_GPU
        if (gpu) {
            play.scene.render_gpu(gpu->world.colorTarget(), pose);
            gpu->compare(gpu->world.colorTarget(), scene_width, scene_height, frame);
        }
#endif
        return frame;
    };
    check_actor_frames(play, session, pool, compareEnemy);

}
}

int main(int argc,char** argv) try {
    if (argc!=3) return 2;
    const bool metal = std::string_view(argv[2]) == "metal";
    TestVideo video(metal);
    if (!metal) mentor_replay(argv[1]);
    mentor_death(argv[1],metal);
    verify(argv[1],metal);
} catch (const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
