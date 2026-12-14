#include "level_fixture.h"
#include "play_fixture.h"
#include "test_check.h"

#include "app/campaign_replay.h"
#include "app/game_audio.h"
#include "app/play_level.h"
#include "geometry/viewport.h"
#include "render/helmet.h"
#include "resources/game_random.h"
#include "resources/sound.h"
#include "resources/sound_bank.h"
#include "world/actor_decision.h"

#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace woe;
using level_fixture::center;
using woe_test::require;
using woe_test::tap;
using Path = std::filesystem::path;
using Events = std::vector<Sound>;

bool heard(const Events& events, char a, char b) {
    return std::any_of(events.begin(), events.end(), [&](Sound s) { return s.key == sound_key(a,b); });
}

void spatial(const Level& original) {
    const Sound source{sound_key('E','2'),0x32};
    const auto here = center(33,123);
    const auto expected = [&](unsigned x, int tag) {
        const auto sound = original.positional(source,x,123,here);
        require((sound ? int(sound->tag) : -1) == tag, "DOS E2 attenuation");
    };
    expected(33,0xf2);
    expected(34,0xf2);
    expected(35,0xb2);
    expected(37,0xb2);
    expected(43,0x72);
    expected(55,0x32);
    expected(76,-1);

    auto cells = level_fixture::with_actors(original,{});
    for (unsigned y = 0; y < 128; ++y)
        std::fill_n(cells.begin()+0x20080+256*y,128,0);
    cells[0x20080+256*40+41] = 0x20;
    const auto level = level_fixture::load_fixture(cells,0x1000000,{},"im028-cost.rsc");
    const auto sample = [&](unsigned x, unsigned y, CameraPose player) {
        const auto result = level.positional(source,x,y,player);
        return result ? int(result->tag) : -1;
    };
    const auto origin = center(40,40);
    require(sample(41,40,origin)==0xf2 && sample(42,40,origin)==0x72 &&
            sample(41,41,origin)==0x72, "Source exclusion or diagonal intermediate");
    require(sample(39,40,origin)==0xf2 && sample(38,40,origin)==0xf2 &&
            sample(40,38,origin)==0xb2, "Vertical endpoint and reverse horizontal");
    for (unsigned distance : {1u,2u,7u,8u,21u,22u,42u,43u}) {
        const int tag = distance <= 1 ? 0xf2 : distance <= 7 ? 0xb2 : distance <= 21 ? 0x72 :
                        distance <= 42 ? 0x32 : -1;
        require(sample(40,40+distance,origin)==tag, "Attenuation threshold");
    }
}

void scripts(const Level& original) {
    level_fixture::Bytes code(0x18);
    code[0x12] = 0x18;
    code.insert(code.end(),{0x2c,0,33,0,123,0x10,'S','6',0,30,0x37,0x10,'A','L',4});
    auto load = [&] {
        return level_fixture::load_fixture(original.decoded(),0x1000000,
                                          level_fixture::scenario_tail(code),"im028-script.rsc");
    };
    auto level = load();
    level.initialize_script(center(33,123));
    const auto commands = level.take_hud_commands();
    require(commands.size()==2 && commands[0].op==HudOpcode::effect && commands[0].sound().tag==0xde &&
            commands[0].sound().key==sound_key('S','6') && commands[1].op==HudOpcode::speech &&
            commands[1].sound().key==sound_key('A','L'), "2C / 37 order and operands");
    code.back()=0xff;
    auto bad = load();
    woe_test::expect_rejection<std::runtime_error>([&]{ bad.initialize_script(center(33,123)); },
                                                   "Invalid script succeeded");
    require(bad.take_hud_commands().empty(), "Rolled back cues");
}

void actor_door(const Path& root) {
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    auto& level = play.assets.level;
    auto& sim = play.simulation;
    prepare_replay(CampaignReplay::actorDoor,session,sim,level,0);
    Events events;
    sim.attach_audio([&](Sound sound){ events.push_back(sound); });
    unsigned held = 0;
    for (unsigned frame = 1; frame <= 600; ++frame) {
        sim.advance(frame * 16000000ULL);
        const auto& actor = level.actor(17);
        if (actor.cell_y() > 56) break;
        if (actor.door_link()==450 && level.doors.state(50)==32) ++held;
    }
    require(held > 8 && heard(events,'D','O') && heard(events,'I','6'), "Actor missed the doorway");
    require(!heard(events,'D','C'), "DC restarted while the actor held both leaves open");
}

void change_level(const Path& root) {
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    GameAudio audio(SoundBank::load(play.assets.archive(),root/"WOE.EXE"));
    Events events;
    std::vector<unsigned> levels;
    unsigned changes = 0;
    play.simulation.attach_audio([&](Sound sound) {
        events.push_back(sound);
        require(audio.play(sound), "Level cue refused");
    }, [&](MusicCue cue, unsigned number) {
        if (cue == MusicCue::level) levels.push_back(number);
        if (cue == MusicCue::volume) ++changes;
    });
    play.simulation.key(SDL_SCANCODE_F10,true);
    play.simulation.key(SDL_SCANCODE_F10,true);
    play.simulation.key(SDL_SCANCODE_F10,false);
    require(changes == 1 && levels == std::vector<unsigned>{0}, "Music binding or repeated volume key");
    std::array<float,SoundBank::block> block{};
    for (unsigned next : {5u,0u,5u,0u}) {
        events.clear();
        play.assets.level.onSound(Sound::gun(0));
        audio.render(block.data(),137);
        play.change_level(next,nullptr);
        require(levels.back() == next, "Missing music transition");
        audio.render(block.data()+137,block.size()-137);
        // Without a HUD, submit() delivers both 000 pages synchronously.
        require(heard(events,'G','0') && events.size()==(next ? 1u : 3u) &&
                (next || (heard(events,'A','N') && heard(events,'A','L'))),
                "Sound binding across level change");
        const int silence = next ? 15 : 129; // G0 or one G0 block + AL + handoff.
        for (int i = 1; i < 256; ++i) {
            audio.render(block.data(),block.size());
            if (i>=silence) require(std::all_of(block.begin(),block.end(),[](float v){return v==0;}),
                                     "Old level sound did not drain");
        }
    }
}

void world_events(const Path& root, PlayLevel& play, Events& events) {
    auto& world = play.assets.level;
    const auto near = center(18,57);
    UseTargets targets;
    targets.door = 50;
    world.use_from_pointer(targets,near);
    require(events.size()==1 && events[0].tag==0xd6 && heard(events,'D','O'), "Door opening");
    for (int i = 0; i < 8; ++i) {
        world.accrue_animation_ticks(30);
        world.sample_animations(center(18,59));
        world.play_door_closures(center(18,59));
    }
    require(events.size()==2 && events.back().tag==0x94 && heard(events,'D','C'),
            "One closing per linked group");

    // 18B2h requests DC on every pass still at 9Ch, then stops at 98h.
    for (int pass = 0; pass < 3; ++pass) world.play_door_closures(center(18,59));
    world.accrue_animation_ticks(30);
    world.sample_animations(center(18,59));
    world.play_door_closures(center(18,59));
    require(events.size()==5 && world.doors.state(50)==0x98, "DOS closing scan duration");

    events.clear();
    auto& sim = play.simulation;
    sim.relocate(center(33,123),0);
    sim.key(SDL_SCANCODE_W,true);
    sim.advance(600000000);
    sim.key(SDL_SCANCODE_W,false);
    require(std::any_of(events.begin(),events.end(),[](Sound s) {
        return s.kind==SoundKind::step && s.tag==0xd4;
    }), "Gait marker");

    auto other = LevelAssets::load(root,5);
    auto& level = other.level;
    events.clear();
    level.bind_sounds(other.actors,[&](Sound sound){ events.push_back(sound); });
    GameRandom general(root/"WOE.RSC"), heading(root/"WOE.RSC",RandomTable::actorHeading);
    ActorStep step{center(14,93),1,1,false,other.actors,general,heading};
    level.update_actor(54,step);
    for (int phase = 1; phase <= 2; ++phase) {
        level.accrue_animation_ticks(30);
        level.sample_animations(step.player);
        level.update_actor(54,step);
    }
    require(events.size()==1 && heard(events,'G','7') && events.front().tag==0xb2, "Subducator attack");
    level.projectiles.advance(level,54,step.player);
    require(events.size()==1, "Early BF impact");
    bool damaged = false;
    level.projectiles.advance(level,2,step.player,[&](std::int8_t) {
        require(events.size()==2 && heard(events,'E','3') && events.back().tag==0xf2,
                "E13F must play E3 before player damage");
        damaged = true;
    });
    require(damaged && events.size()==2, "Missing or duplicate BF impact");
}

void skip_briefing(const Path& root, Helmet& helmet) {
    Events events;
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    auto& sim = play.simulation;
    auto bank = SoundBank::load(play.assets.archive(),root/"WOE.EXE");
    const auto speech = Sound::speech(sound_key('A','L'));
    const auto al = bank.samples.at(bank.sample(speech).value()).pcm;
    require(al.size()==50686, "Unexpected AL size");
    GameAudio audio(std::move(bank));
    sim.attach_audio([&](Sound sound) {
        events.push_back(sound);
        require(audio.play(sound), "Briefing voice refused");
    });
    auto& hud = woe_test::attach_hud(play,session,helmet.resources());
    std::array<float,SoundBank::block> block{};
    hud.advance(420);
    require(events.size()==1 && heard(events,'A','N'), "First page");
    for (int i=0; i<27; ++i) audio.render(block.data(),block.size());
    tap(sim,SDL_SCANCODE_SPACE);
    require(events.size()==2 && events.back().key==speech.key, "Space must replace AN with AL");
    // At 79D8h DOS still had 40286 bytes. H4 and the first game pass
    // brought the remaining count to 27486 at 155Ah.
    for (std::size_t offset=0; offset<50800; offset+=block.size()) {
        if (offset==10400) {
            hud.advance(215);
            tap(sim,SDL_SCANCODE_SPACE);
            hud.advance(300);
            require(!hud.modal() && events.size()==2, "Second skip generated another cue");
        }
        if (offset==23200) require(!audio.play(Sound::gun(0)), "AL must still block effects in game");
        audio.render(block.data(),137);
        audio.render(block.data()+137,block.size()-137);
        for (std::size_t i=0; i<block.size(); ++i)
            require(block[i]==(offset+i<al.size() ? al[offset+i] : 0.f), "AL sequence or padding");
    }
    require(!audio.play(Sound::gun(0)), "AL released before the empty IRQ");
    audio.render(block.data(),block.size());
    require(std::equal(block.begin(),block.end(),al.begin()+50000), "AL DMA handoff at 643Bh");
    require(audio.play(Sound::gun(0)), "Effects still blocked after AL");
}

using Trace = std::vector<std::tuple<std::uint64_t, SoundKind, std::uint16_t, std::uint8_t>>;

Trace gameplay(const Path& root, Helmet& helmet, unsigned fps) {
    Trace trace;
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    auto& sim = play.simulation;
    auto& hud = woe_test::attach_hud(play,session,helmet.resources());
    hud.advance(25000);
    sim.reset(0);
    sim.attach_audio([&](Sound sound) {
        trace.emplace_back(sim.elapsed_ticks(),sound.kind,sound.key,sound.tag);
    });

    // Sample input at its timestamp, even when it falls between two frames.
    std::uint64_t frame = 1;
    const auto until = [&](unsigned ms) {
        const auto end = std::uint64_t(ms)*1000000;
        while (frame*1000000000/fps < end) sim.advance(frame++*1000000000/fps);
        sim.advance(end);
    };
    sim.key(SDL_SCANCODE_UP,true);
    until(2000);
    sim.key(SDL_SCANCODE_LSHIFT,true);
    until(5000);
    sim.key(SDL_SCANCODE_UP,false);
    until(5100);
    sim.key(SDL_SCANCODE_LSHIFT,false);
    until(7000);
    sim.key(SDL_SCANCODE_LALT,true);
    until(7100);
    sim.key(SDL_SCANCODE_RIGHT,true);
    until(9000);
    sim.key(SDL_SCANCODE_RIGHT,false);
    sim.key(SDL_SCANCODE_LALT,false);
    until(10000);
    tap(sim,SDL_SCANCODE_F2);
    until(10400);
    sim.key(SDL_SCANCODE_LCTRL,true);
    until(15000);
    sim.key(SDL_SCANCODE_LCTRL,false);
    until(16000);
    return trace;
}

std::vector<std::uint64_t> idle_actors(const Path& root, unsigned fps, bool historical) {
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    auto& sim = play.simulation;
    sim.reset(0);
    if (historical) sim.replay_cell_animations(false);
    std::vector<std::uint64_t> ticks;
    sim.attach_audio([&](Sound sound) {
        if (sound.key != sound_key('I','0')) return;
        require(sound.tag == 0x1e,"Idle actor priority");
        ticks.push_back(sim.elapsed_ticks());
    });
    for (unsigned frame = 1; frame <= 22*fps; ++frame) sim.advance(1000000000ull*frame/fps);
    return ticks;
}

void cadence(const Path& root, Helmet& helmet) {
    // Keep the IM-028D native baseline for historical journal playback.
    const auto idle = idle_actors(root,30,true);
    require(idle.size()==26 && idle[6]==2020 && idle[7]==2024,"Idle actor retrigger");
    for (unsigned fps : {60u,144u}) require(idle_actors(root,fps,true)==idle,"Frame-dependent actors");
    // Six extra gameplay draws per 000 pulse shift the timing of I0. This
    // is a native regression trace, not a DOS capture at 4-tick resolution.
    const std::vector<std::uint64_t> current{
        636,668,752,772,784,836,888,900,928,980,1120,1132,1260,2056,2588,2820,2936,2956,
        3344,3376,3420,3440,3468,3700,3860,4028,4092,4344,4432,4436,4508,5016,5132,5288,5404,5536};
    for (unsigned fps : {30u,60u,144u})
        require(idle_actors(root,fps,false)==current,"Cell animation changed I0 timing across frames");
    const auto trace = gameplay(root,helmet,30);
    for (unsigned fps : {12u,60u,144u}) require(gameplay(root,helmet,fps)==trace, "Frame-dependent cues");
    std::vector<std::uint64_t> steps, shots;
    for (const auto& [tick,kind,key,tag] : trace) {
        if (kind==SoundKind::step) {
            require(tag==0xd4, "Step priority");
            steps.push_back(tick);
        }
        if (key==sound_key('G','0')) shots.push_back(tick);
    }
    require(steps.size()==10 && steps[0]==128 && steps[1]==384, "Walking marker");
    for (unsigned i=3; i<8; ++i) require(steps[i]-steps[i-1]==128, "Running marker");
    require(steps[8]>7*256 && steps[9]-steps[8]==256, "Stopped or lateral steps");
    require(shots.size()==10, "Held Ctrl count");
    for (std::size_t i=1; i<shots.size(); ++i) require(shots[i]-shots[i-1]==120, "Reload cadence");
}

void artifact(const Path& root, Helmet& helmet) {
    Events events;
    PlaySession session(root);
    PlayLevel play(root,9,center(64,62),1,1,session);
    auto& sim = play.simulation;
    auto& hud = woe_test::attach_hud(play,session,helmet.resources());
    hud.select(HudMode::inventory);
    sim.attach_audio([&](Sound sound){ events.push_back(sound); });
    tap(sim,SDL_SCANCODE_P);
    require(session.inventory.slots()[0]==0x2d && events.empty(), "009 pickup");
    for (int i=0; i<4; ++i) tap(sim,SDL_SCANCODE_U);
    require(events.size()==3 && std::all_of(events.begin(),events.end(),[](Sound sound) {
        return sound.key==sound_key('S','7') && sound.tag==0xff;
    }), "One S7 per artifact charge");
}

void interrupted_message(HudSession& hud, Events& events) {
    events.clear();
    hud.submit({{HudOpcode::message,{sound_key('A','A'),sound_key('F','0')},8,{1}}});
    const auto display = [&] {
        const auto start = events.size();
        hud.advance(4);
        require(events.size()==start+1 && events.back().key==sound_key('F','0'), "First noise update");
        for (int i=0; i<5; ++i) hud.advance(4);
        require(events.size()==start+2 && events.back().key==sound_key('A','A'), "Message display");
    };
    display();
    hud.advance(4);
    hud.submit({{HudOpcode::conversation,{sound_key('A','H')},5120,{1}}});
    require(events.size()==3 && events.back().kind==SoundKind::conversation, "15h lost cancellation");
    hud.advance(5120);
    display();
    for (int i=0; i<3; ++i) hud.advance(4);
    require(events.size()==5, "Message duration was not restored");
    hud.advance(4);
    require(events.size()==6 && events.back().key==sound_key('F','0'), "Exit noise at phase 9");
    for (int i=0; i<5; ++i) hud.advance(4);
    require(events.size()==6, "Repeated noise");
}

void presentation(Helmet& helmet, PlaySession& session, PlayLevel& play, Events& events) {
    auto& sim = play.simulation;
    auto& hud = woe_test::attach_hud(play,session,helmet.resources());
    for (int i = 0; i < 25000 && hud.modal(); ++i) hud.advance(1);
    require(!hud.modal() && events.size()==2 && events[0].key==sound_key('A','N') &&
            events[1].key==sound_key('A','L'), "Briefing SPC");
    interrupted_message(hud,events);
    events.clear();
    hud.submit({{HudOpcode::message,{sound_key('A','A'),sound_key('F','0')},2,{1}}});
    require(events.empty(), "Message played at enqueue");
    for (int i = 0; i < 20; ++i) hud.advance(1);
    require(events.size()==3 && events[0].key==sound_key('F','0') && events[1].key==sound_key('A','A') &&
            events[2].key==events[0].key, "Portrait noise and delayed speech");
    events.clear();
    hud.submit({{HudOpcode::conversation,{sound_key('A','H')},1,{1}}});
    hud.advance(1);
    require(heard(events,'A','H'), "Conversation");
    hud.campaign.movie(sound_key('A','3'),20);
    for (int i = 0; i < 5000 && hud.campaign.active(); ++i) {
        hud.campaign.presented();
        hud.campaign.tick();
    }
    require(events.size()==2 && events.back().key==sound_key('S','H') &&
            events.back().kind==SoundKind::direct, "A3 frame 7");

    events.clear();
    tap(sim,SDL_SCANCODE_F2);
    tap(sim,SDL_SCANCODE_F2);
    tap(sim,SDL_SCANCODE_LCTRL);
    tap(sim,SDL_SCANCODE_LCTRL);
    require(events.size()==2 && heard(events,'0','1') && heard(events,'G','0'), "Mode change and firing");
    require(session.inventory.insert(0x2d), "Artifact");
    tap(sim,SDL_SCANCODE_F4);
    tap(sim,SDL_SCANCODE_1);
    tap(sim,SDL_SCANCODE_U);
    require(heard(events,'S','7'), "Artifact use");
    sim.reset(0);
    sim.key(SDL_SCANCODE_F8,true);
    sim.advance(32000000);
    sim.key(SDL_SCANCODE_F8,false);
    require(heard(events,'0','7'), "Infrared mode committed");
    session.player.condition(SuitSystem::battery)=0x1000; // Leave room for ambient recharge.
    session.player.condition(SuitSystem::infrared)=0x8000;
    sim.advance(300000000);
    require(heard(events,'1','2'), "Infrared disengaged");
    session.player.condition(SuitSystem::shield)=0x4000;
    session.player.take_hit(1,session.random,session.inventory);
    require(heard(events,'0','9'), "Shield crossing");
}
}

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    const Path root(argv[1]);
    Events events;
    Helmet helmet(root,Viewport(1));
    actor_door(root);
    change_level(root);
    skip_briefing(root,helmet);
    cadence(root,helmet);
    artifact(root,helmet);
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    play.simulation.attach_audio([&](Sound sound){ events.push_back(sound); });
    spatial(play.assets.level);
    scripts(play.assets.level);
    presentation(helmet,session,play,events);
    events.clear();
    world_events(root,play,events);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
