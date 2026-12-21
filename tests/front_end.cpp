#include "app/campaign.h"
#include "app/preferences.h"
#include "app/save_slot.h"
#include "resources/menu_art.h"
#include "resources/rsc_archive.h"
#include "test_check.h"
#include "reference_digest.h"

#include <SDL3/SDL_scancode.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
using Path = std::filesystem::path;

void preferences(const Path& file) {
    Preferences p;
    require(p.bindings.valid() && p.bindings.action(SDL_SCANCODE_F10)==SDL_SCANCODE_BACKSPACE &&
            p.bindings.action(SDL_SCANCODE_F11)==SDL_SCANCODE_F10,"DOS pause and native music keys");
    require(!p.dynamicLighting,"Lighting must be opt-in");
    p.dynamicLighting=true;
    p.scale = 5;
    p.gpu = p.fullscreen = true;
    p.female = true;
    p.difficulty = 3;
    p.bindings.assign(0,Bindings::mouse(1));
    p.modern=true;
    p.aspect=3;
    p.vsync=false;
    p.helmetFrame=false;
    p.fov=120;
    p.active().assign(0,SDL_SCANCODE_Z);
    require(p.active().assign(56,SDL_SCANCODE_W) && p.active().assign(67,SDL_SCANCODE_W) &&
            !p.active().assign(57,SDL_SCANCODE_W) && !p.active().assign(57,SDL_SCANCODE_TAB),
            "Instrument conflict domains");
    p.store(file);
    Preferences q;
    require(q.load(file) && q.scale == 5 && q.fullscreen && q.gpu && q.female && q.difficulty == 3,
            "Lost configuration");
    for (std::size_t i=0; i<Bindings::size(); ++i)
        require(p.bindings.code(i) == q.bindings.code(i),"Lost binding");
    require(q==p && q.modern && q.active().code(0)==SDL_SCANCODE_Z,"Lost modern preferences");
    require(q.active().instrument(SDL_SCANCODE_W,HudMode::inventory) == SDL_SCANCODE_LEFT &&
            q.active().instrument(SDL_SCANCODE_W,HudMode::automap) == SDL_SCANCODE_LEFT &&
            q.active().action(SDL_SCANCODE_Z) == SDL_SCANCODE_W, "Lost instrument assignments");
    q.savedLighting=true;
    q.dynamicLighting=false;
    q.store(file);
    require(q.load(file) && q.dynamicLighting,"CLI preview leaked into preferences");
    std::ifstream input(file);
    std::vector<std::string> lines;
    for (std::string line;std::getline(input,line);) lines.push_back(line);
    input.close();
    lines.front()[3]='4';
    lines.pop_back();
    {
        std::ofstream old(file);
        for (const auto& line:lines) old << line << '\n';
    }
    require(q.load(file) && !q.dynamicLighting && q.active().code(0)==SDL_SCANCODE_Z &&
            q.active().instrument(SDL_SCANCODE_W,HudMode::automap)==SDL_SCANCODE_LEFT,"WOE4 migration");
    q.modern=false;
    require(q.active().code(0)==Bindings::mouse(1),"Overwritten classic bindings");
    {
        std::ofstream old(file);
        old << "WOE1 10 5 5 10 0 1 1 1 0 ";
        for (std::size_t i=0; i<Bindings::size(); ++i) old << p.bindings.code(i) << ' ';
    }
    require(q.load(file) && !q.modern && q.helmetFrame && !q.fov && q.vsync &&
            q.active().code(0)==Bindings::mouse(1),"Legacy settings migration");
    p.fov=125;
    p.store(file);
    require(!q.load(file) && q.fov==0,"Out of range FOV accepted");
    std::ofstream(file) << "WOE1 10 5 6 10 0 1 1 1 0";
    require(!q.load(file) && q.scale == 5,"Bad settings replaced valid profile");
    std::ofstream(file) << "WOE1 10 5 3 10 0 1 1 1 0 26 26";
    require(!q.load(file) && q.scale == 5,"Duplicate binding");
}

void title(const Path& root, RscArchive& archive, const HudResources& resources) {
    MenuArt menu(archive,root/"WOE.EXE",resources.cursors[6]);
    // RGB scanout of all 320 x 240 logical pixels including the DOS pointer.
    const auto digest = [](const std::vector<std::uint32_t>& pixels) {
        std::uint64_t hash = 14695981039346656037ull;
        for (auto pixel : pixels)
            for (unsigned shift : {24,16,8}) hash = (hash ^ ((pixel>>shift)&255))*1099511628211ull;
        return hash;
    };
    const std::vector<std::string> main{"NEW GAME","LOAD GAME","GAME OPTIONS","INTRO SEQUENCE","QUIT TO DOS"};
    const std::vector<std::string> difficulty{"EASY","STANDARD","DIFFICULT"};
    require(digest(menu.draw(main,0,MenuPage::title)) == 0xf0d20ba27dab6e61ull,"DOS title scanout");
    require(digest(menu.draw({"MALE","FEMALE"},0,MenuPage::suits)) == 0x3f450447f62024bdull,"DOS suits");
    require(digest(menu.draw(difficulty,0,MenuPage::difficulty)) == 0x65a965f076445b13ull,"DOS easy");
    require(digest(menu.draw(difficulty,1,MenuPage::difficulty)) == 0x2a669572e8bffe8dull,"DOS standard");
}

void opening(const HudResources& resources,RscArchive& archive) {
    CampaignPresentation movie(archive,resources.scrollPalette,resources.defeat);
    unsigned sounds = 0;
    movie.onSound = [&](Sound) { ++sounds; };
    for (char scene : std::string("012C654")) {
        if (scene == 'C') movie.scroll(true);
        else movie.movie(sound_key('A',scene),scene == '0' ? 10 : 20);
        unsigned ticks = 0;
        while (movie.active() && ticks < 60000) {
            if (movie.has_image()) require(movie.image().size()==76800,"Movie pixels");
            movie.presented();
            movie.tick();
            ++ticks;
        }
        require(ticks > 128 && !movie.active(),"Incomplete presentation");
        std::cout << scene << " ticks " << ticks << '\n';
    }
    // Every triple in the seven original SND files has a zero key.
    // The single nonzero movie cue belongs to level 003, A3 frame 7.
    require(sounds == 0,"Unexpected effect during opening");
    movie.movie(sound_key('A','3'),20);
    while (movie.active()) {
        movie.presented();
        movie.tick();
    }
    require(sounds == 1,"Missing A3 sound");
    movie.reset();
    movie.reveal();
    unsigned ticks = 0;
    while (movie.active() && ticks < 200) {
        movie.presented();
        movie.tick();
        ++ticks;
    }
    require(ticks >= 100 && ticks <= 104 && !movie.transform(),"Arrival fade");
}

void play(Campaign& game, std::uint64_t& now, unsigned frames) {
    auto& l = game.level;
    auto& sim = l.simulation;
    for (unsigned i=0; i<frames; ++i) {
        sim.set_use_targets(l.scene.use_targets());
        now += 16666667;
        sim.advance(now);
        if (sim.ready_to_load()) {
            require(l.assets.level.requested_level()==1,"Unexpected destination");
            l.change_level(1,nullptr,now);
        }
        if (sim.modal() && i%10 == 0) {
            sim.key(SDL_SCANCODE_SPACE,true);
            sim.key(SDL_SCANCODE_SPACE,false);
        }
        const bool retained = sim.modal() && i != 0;
        if (!retained) {
            const auto shading = game.session.player.infrared_active() ? Shading::infrared : Shading::original_static;
            if (l.scene.lighting_scene())
                l.scene.render(sim.pose(),shading,nullptr,LevelObjects::all,sim.item_animation_ticks());
            else
                l.scene.prepare_targets(sim.pose(),shading,sim.item_animation_ticks());
        }
        if (l.hud->page.screen < 0 && !l.hud->campaign.active()) {
            sim.update_sight(l.scene.sight_candidates());
            sim.prepare_item_readouts(l.scene.use_targets());
        }
        game.published(retained,false);
        game.journal.append({SessionEvent::Kind::frame,0,int(retained)});
    }
}

void compare(const Campaign& a, const Campaign& b) {
    const auto& sim = a.level.simulation;
    const auto& restored = b.level.simulation;
    const auto p = sim.pose(), q = restored.pose();
    require(p.x == q.x && p.y == q.y && p.heading == q.heading &&
            sim.elapsed_ticks() == restored.elapsed_ticks() &&
            sim.movement().speeds() == restored.movement().speeds(),"Save position or time");
    require(a.session.player.health == b.session.player.health &&
            a.session.player.infrared_active() == b.session.player.infrared_active() &&
            a.session.inventory.slots() == b.session.inventory.slots() &&
            a.session.random.position() == b.session.random.position() &&
            a.session.actorHeadingRandom.position() == b.session.actorHeadingRandom.position() &&
            a.session.scenario->variables == b.session.scenario->variables,"Session mismatch");
    const auto& left = a.level.assets.level;
    const auto& right = b.level.assets.level;
    require(woe_test::fingerprint(left.instances().cells) == woe_test::fingerprint(right.instances().cells),
            "Cell phases after replay");
    for (std::size_t i=0; i<left.instances().entities.size(); ++i)
        require(left.instances().entities[i].raw == right.instances().entities.at(i).raw,"Actor state");
    for (std::size_t i=0; i<left.panels().size(); ++i)
        require(left.doors.state(i) == right.doors.state(i),"Door state");
    require(left.exploration_revision()==right.exploration_revision() &&
            left.ground_objects().size()==right.ground_objects().size(),"Exploration or pickup");
    for (unsigned y=0;y<128;++y)
        for (unsigned x=0;x<128;++x)
            require(left.attribute(x,y,6)==right.attribute(x,y,6) &&
                    left.attribute(x,y,9)==right.attribute(x,y,9),"A6 or live A9 mismatch");
}

void restore(const Path& root, Helmet& helmet, const Path& file) {
    Campaign a(root,2,0,{},1,1,&helmet);
    a.begin_hud(helmet,HudMode::search,true);
    a.level.set_dynamic_lighting(true);
    a.level.scene.render();
    auto& sim = a.level.simulation;
    std::uint64_t now = 1000000000;
    sim.record(a.journal,now);
    sim.attach_audio({},[](MusicCue,unsigned){});
    sim.key(SDL_SCANCODE_F10,true);
    sim.key(SDL_SCANCODE_F10,false);
    play(a,now,360);
    require(!sim.modal(),"Briefing did not finish");
    sim.key(SDL_SCANCODE_F8,true);
    sim.key(SDL_SCANCODE_W,true);
    sim.pointer(3.5f,-4.25f);
    play(a,now,4); // Release before the tenth-visit repeat.
    sim.key(SDL_SCANCODE_F8,false);
    sim.key(SDL_SCANCODE_W,false);
    play(a,now,12);
    require(a.session.player.infrared_active(),"Infrared was not activated");
    sim.controls(true,false);
    sim.pointer(77,0);
    play(a,now,4);
    sim.controls(true,true);
    sim.pointer(-12,10);
    sim.controls(true,false);
    sim.controls(true,true,true);
    sim.key(SDL_SCANCODE_F6,true);
    sim.key(SDL_SCANCODE_F6,false);
    sim.key(SDL_SCANCODE_KP_PLUS,true);
    sim.key(SDL_SCANCODE_KP_PLUS,false);
    sim.key(SDL_SCANCODE_M,true);
    sim.key(SDL_SCANCODE_M,false);
    sim.controls(true,false);
    a.journal.name = "CHECK";
    for (unsigned i=0; i<3; ++i) {
        a.journal.write(file);
        Campaign b(root,2,0,{},1,1,&helmet);
        b.begin_hud(helmet,HudMode::search,true);
        b.level.set_dynamic_lighting(true);
        require(b.restore(SaveSlot::read(file)),"Restore cancelled");
        compare(a,b);
        require(b.level.simulation.sonar.radius() == 2 && b.level.hud->state.mapMarks[0] &&
                b.level.hud->state.mapMarks == a.level.hud->state.mapMarks, "Modern HUD replay");
        auto later = now + 5000000000;
        b.level.simulation.record(b.journal,later);
        sim.reset(now);
        play(a,now,30);
        play(b,later,30);
        compare(a,b);
    }
}

void ambient_timing(const Path& root) {
    PlaySession session(root);
    PlayLevel play(root,0,{},1,1,session);
    auto& sim = play.simulation;
    auto& level = play.assets.level;
    const auto& cells = level.instances().cells;
    const auto before = cells.at(2).image();
    sim.reset(0);
    sim.advance(235000000); // 60 PIT ticks accumulated, sampled on the next pass.
    require(sim.elapsed_ticks() == 60 && cells[2].image() == before, "Early cell animation");
    sim.advance(250000000);
    require(cells[2].image() == before+1, "Missing cell animation outside the view");
    play.change_level(2,nullptr,250000000);
    play.change_level(0,nullptr,250000000);
    require(level.instances().cells.at(2).image() == before, "Cell phase survived level replacement");
}

void control_revisions(const Path& root, Helmet& helmet, const Path& file) {
    using Kind = SessionEvent::Kind;
    Campaign start(root,1,0,{},1,1,&helmet);
    start.begin_hud(helmet,HudMode::search,false);
    std::uint64_t now = 0;
    start.level.simulation.record(start.journal,now);
    // Construct an actual pre-001G prefix with neither cell updates nor their random draws.
    require(start.journal.events.at(1).kind == Kind::cellAnimations, "Missing cell animation marker");
    start.journal.events.erase(start.journal.events.begin()+1);
    start.level.simulation.replay_cell_animations(false);
    play(start,now,360);
    start.journal.name = "RULES";
    start.journal.append({Kind::modern,0,0});
    start.journal.append({Kind::key,0,SDL_SCANCODE_F1,1});
    start.journal.append({Kind::key,0,SDL_SCANCODE_F1,0});
    start.journal.append({Kind::key,0,SDL_SCANCODE_LCTRL,1});
    start.journal.append({Kind::key,0,SDL_SCANCODE_LCTRL,0});
    start.journal.write(file);
    Campaign loaded(root,1,0,{},1,1,&helmet);
    loaded.begin_hud(helmet,HudMode::search,false);
    loaded.level.set_dynamic_lighting(true);
    require(loaded.restore(SaveSlot::read(file)) && loaded.session.weapons.reload_ticks() == 120,
            "001E journal lost its original shot");
    require(!loaded.level.assets.level.projectiles.flashes().empty(), "No flash during save replay");
    require(loaded.level.assets.level.instances().cells.at(2).group() == 0 &&
            loaded.session.random.position() == start.session.random.position(), "Historical cell draws");
    auto& sim = loaded.level.simulation;
    sim.record(loaded.journal,now);
    require(loaded.journal.events.at(loaded.journal.events.size()-2).kind == Kind::cellAnimations,
            "Missing cell animation boundary");
    require(loaded.journal.events.back().kind == Kind::instruments, "Missing live rules boundary");
    play(loaded,now,32); // More than the 120 PIT ticks of the first recharge.
    require(!loaded.session.weapons.reload_ticks() && sim.mode() == HudMode::search, "Legacy shot cooldown");
    sim.key(SDL_SCANCODE_LCTRL,true);
    sim.key(SDL_SCANCODE_LCTRL,false);
    require(!loaded.session.weapons.reload_ticks(), "Legacy permission leaked into live game");
    loaded.journal.write(file);
    Campaign mixed(root,1,0,{},1,1,&helmet);
    mixed.begin_hud(helmet,HudMode::search,false);
    require(mixed.restore(SaveSlot::read(file)) && !mixed.session.weapons.reload_ticks(),
            "001F journal inherited 001E fire permission");
    compare(loaded,mixed);
}

void moving_door(const Path& root, Helmet& helmet, const Path& file) {
    const CameraPose near{0x128000,0x398000,0xc00};
    Campaign original(root,1,0,near,1,1,&helmet);
    original.begin_hud(helmet,HudMode::search,false);
    std::uint64_t now = 0;
    auto& simulation = original.level.simulation;
    simulation.record(original.journal,now);
    play(original,now,360);
    simulation.key(SDL_SCANCODE_SPACE,true);
    play(original,now,1);
    simulation.key(SDL_SCANCODE_SPACE,false);
    const auto phase = original.level.assets.level.doors.state(50);
    require(phase && *phase>0 && *phase<32,"Door did not start moving");
    original.journal.name = "DOOR";
    original.journal.write(file);
    Campaign loaded(root,1,0,near,1,1,&helmet);
    loaded.begin_hud(helmet,HudMode::search,false);
    loaded.level.set_dynamic_lighting(true);
    require(loaded.restore(SaveSlot::read(file)),"Door load");
    loaded.level.scene.render(near);
    compare(original,loaded);
    auto later = now;
    play(original,now,48);
    play(loaded,later,48);
    compare(original,loaded);
    require(loaded.level.assets.level.doors.state(50)!=phase,"Restored door stalled");
}

// A controlled initial pose facing the real 000 exit. The journal must
// reproduce the selection, fade, script and arrival, without forcing a load.
void across_exit(const Path& root, Helmet& helmet, const Path& file) {
    const CameraPose exit{0x048000,0x018000,0xc00};
    Campaign original(root,1,0,exit,1,1,&helmet);
    original.begin_hud(helmet,HudMode::search,false);
    std::uint64_t now = 0;
    auto& simulation = original.level.simulation;
    simulation.record(original.journal,now);
    play(original,now,360);
    require(!simulation.modal() && !original.level.assets.level.number(),"Missing 000 gameplay");
    simulation.key(SDL_SCANCODE_SPACE,true);
    play(original,now,4);
    simulation.key(SDL_SCANCODE_SPACE,false);
    play(original,now,120);
    original.journal.level = original.level.assets.level.number();
    require(original.journal.level == 1 && !simulation.modal(),"000 fade or arrival");
    original.journal.name = "EXIT";
    original.journal.write(file);
    Campaign loaded(root,1,0,exit,1,1,&helmet);
    loaded.begin_hud(helmet,HudMode::search,false);
    require(loaded.restore(SaveSlot::read(file)),"Transition load");
    compare(original,loaded);
    Campaign divergent(root,1,0,{},1,1,&helmet);
    divergent.begin_hud(helmet,HudMode::search,false);
    woe_test::expect_rejection<std::runtime_error>([&]{ divergent.restore(SaveSlot::read(file)); },
                                                   "Journal bypassed the exit");
    compare(original,loaded);
}

// Controlled starts test reconstruction on independent later scenes. Only
// journals starting at 000 and following the actual exits are writable.
void later_scenes(const Path& root, Helmet& helmet) {
    for (const auto number : {3u,5u,6u,9u,10u,11u}) {
        std::optional<CameraPose> start;
        if (number==10) start = CameraPose{0x168000,0x798000,0};
        Campaign source(root,1,number,start,1,1,&helmet);
        source.begin_hud(helmet,HudMode::search,false);
        std::uint64_t now = 0;
        source.level.simulation.record(source.journal,now);
        play(source,now,120);
        if (number==10) {
            source.level.simulation.key(SDL_SCANCODE_P,true);
            source.level.simulation.key(SDL_SCANCODE_P,false);
            require(source.session.inventory.count(46)==1,"Key pickup");
        }
        source.journal.level = number;
        Campaign target(root,1,number,start,1,1,&helmet);
        target.begin_hud(helmet,HudMode::search,false);
        require(!target.restore(source.journal,[](unsigned){return false;}),"Cancelled load ran");
        require(target.restore(source.journal),"Later level load failed");
        compare(source,target);
    }
}
}

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    const Path root(argv[1]);
    const auto file = std::filesystem::temp_directory_path() /
        ("woe-front-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    preferences(file);
    RscArchive archive(root/"WOE.RSC");
    Helmet helmet(root,Viewport{});
    title(root,archive,helmet.resources());
    opening(helmet.resources(),archive);
    restore(root,helmet,file);
    ambient_timing(root);
    control_revisions(root,helmet,file);
    moving_door(root,helmet,file);
    across_exit(root,helmet,file);
    later_scenes(root,helmet);
    std::filesystem::remove(file);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
