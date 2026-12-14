#include "app/bindings.h"
#include "app/campaign_replay.h"
#include "app/play_level.h"
#include "app/test_poses.h"
#include "geometry/viewport.h"
#include "play_fixture.h"
#include "test_check.h"

#include <SDL3/SDL_scancode.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
using woe_test::tap;

struct Fixture {
    PlaySession session;
    Helmet helmet;
    PlayLevel play;
    PlaySimulation& sim;
    HudSession& hud;
    Level& level;
    Bindings profile = Bindings::modern();

    explicit Fixture(const std::filesystem::path& dir)
        : session(dir), helmet(dir,Viewport{}), play(dir,0,{},1,1,session,helmet.shared_bank()),
          sim(play.simulation), hud(woe_test::attach_hud(play,session,helmet.resources())), level(play.assets.level) {
        for (unsigned i = 0; i < 32 && hud.modal(); ++i) hud.advance(4096);
        require(!hud.modal(),"Initial briefing");
        sim.controls(true,false);
        sim.reset(0);
    }

    void press(int key) {
        const auto logical = sim.cursor_active() ? profile.instrument(key,sim.mode()) : profile.action(key);
        require(logical > 0 && logical < SDL_SCANCODE_COUNT, "Missing binding");
        tap(sim,static_cast<SDL_Scancode>(logical));
    }
    void click(const HudResources::ActiveArea& area, bool secondary = false) {
        const auto cursor = hud.state.cursor.value();
        const unsigned x = (area.left + area.right)/2, y = (area.top + area.bottom)/2;
        sim.pointer(float(x) - cursor[0], float(y) - cursor[1]);
        tap(sim,secondary ? SDL_SCANCODE_RCTRL : SDL_SCANCODE_LCTRL);
    }
    Interaction aim(CameraPose pose) {
        sim.relocate(pose,0);
        const auto targets = sim.refreshTargets();
        sim.set_use_targets(targets);
        return sim.interaction(targets);
    }
};

void permissions(const std::filesystem::path& dir, bool modern, bool frame, bool custom) {
    Fixture game(dir);
    game.helmet.configure(Viewport::expanded(428,240,1,100,frame));
    auto& sim = game.sim;
    auto& inventory = game.session.inventory;
    auto& weapons = game.session.weapons;
    auto& battery = game.session.player.condition(SuitSystem::battery);
    sim.controls(modern,false);
    if (!modern) game.profile = Bindings::interactive();
    int trigger = modern ? Bindings::mouse(SDL_BUTTON_LEFT) : int(SDL_SCANCODE_LCTRL);
    auto use = modern ? SDL_SCANCODE_Q : SDL_SCANCODE_U;
    auto drop = modern ? SDL_SCANCODE_G : SDL_SCANCODE_D;
    if (custom) {
        trigger = SDL_SCANCODE_J;
        use = SDL_SCANCODE_Y;
        drop = SDL_SCANCODE_B;
        require(game.profile.assign(13,trigger) && game.profile.assign(17,use) &&
                game.profile.assign(modern ? 48 : 3,drop), "Rebind trigger and inventory commands");
    }
    for (int i = 0; i < 7; ++i) {
        game.press(SDL_SCANCODE_F1+i);
        const auto mode = static_cast<HudMode>(i);
        const bool attack = mode == HudMode::attack;
        const bool items = mode == HudMode::inventory;
        const auto shots = game.level.projectiles.records().size();
        weapons.advance(65535);
        weapons.select(1);
        const auto charge = battery;
        const auto random = game.session.random.position();
        game.press(trigger);
        require(attack || game.session.random.position() == random, "Forbidden shot consumed random draw");
        require(sim.mode() == mode && game.level.projectiles.records().size() == shots + attack &&
                bool(weapons.reload_ticks()) == attack && bool(weapons.flash_ticks()) == attack &&
                battery == charge - (attack ? weapons.catalog[1].cost : 0), "Trigger permission or side effect");
        inventory.select(0);
        inventory.replace_selected(0x2d);
        game.press(use);
        require(inventory.slots()[0] == (items ? 0x36 : 0x2d), "Item use outside inventory");
        const auto drops = game.level.ground_objects().size();
        game.press(drop);
        require(game.level.ground_objects().size() == drops + items &&
                inventory.slots()[0] == (items ? Inventory::empty : 0x2d), "Drop permission");
        weapons.select(0);
        game.press(SDL_SCANCODE_2);
        require(weapons.selected() == unsigned(attack || mode == HudMode::weapons) &&
                inventory.selected() == unsigned(items) &&
                game.hud.state.selectedSystem == unsigned(mode == HudMode::systems), "Panel selection leaked");
        game.press(SDL_SCANCODE_M);
        require(bool(game.hud.state.mapMarks[0]) == (mode == HudMode::automap), "Map mark permission");
        game.press(SDL_SCANCODE_C);
        const auto beforeScan = battery;
        game.press(modern ? SDL_SCANCODE_X : SDL_SCANCODE_S);
        sim.sonar.update(game.level,sim.pose(),game.session.player,game.session.random,sim.sonarVisibility);
        require(battery == beforeScan - (mode == HudMode::automap ? 0x3000 : 0), "Scan permission");
    }
}

void held_trigger(const std::filesystem::path& dir, bool modern) {
    Fixture game(dir);
    auto& sim = game.sim;
    auto& weapons = game.session.weapons;
    sim.controls(modern,false);
    if (!modern) game.profile = Bindings::interactive();
    require(game.profile.assign(13,SDL_SCANCODE_J), "Custom trigger");
    const auto trigger = static_cast<SDL_Scancode>(game.profile.action(SDL_SCANCODE_J));
    sim.key(trigger,true);
    sim.advance_demo(4);
    require(!weapons.reload_ticks() && sim.mode() == HudMode::search, "Trigger entered ATTACK");
    game.press(SDL_SCANCODE_F2);
    sim.advance_demo(4);
    require(weapons.reload_ticks() == 120, "Held trigger ignored in ATTACK");
    game.press(SDL_SCANCODE_F3);
    sim.advance_demo(4);
    require(weapons.reload_ticks() == 116, "Switch reset recharge");
    for (int i = 0; i < 32; ++i) sim.advance_demo(4);
    require(!weapons.reload_ticks() && sim.mode() == HudMode::weapons, "Held trigger leaked into WEAPONS");
    sim.key(trigger,false);
    game.press(SDL_SCANCODE_F2);
    if (modern) {
        for (bool pinned : {false,true}) {
            sim.key(trigger,true);
            require(weapons.reload_ticks() == 120, "Remapped trigger blocked");
            sim.controls(true,true,pinned);
            weapons.advance(120);
            sim.advance_demo(4);
            sim.key(trigger,false);
            sim.key(SDL_SCANCODE_LCTRL,true);
            sim.advance_demo(4);
            sim.controls(true,false);
            sim.advance_demo(4);
            sim.key(SDL_SCANCODE_LCTRL,false);
            require(!weapons.reload_ticks(), "Cursor transition fired");
        }
    }
    auto& battery = game.session.player.condition(SuitSystem::battery);
    weapons.select(1);
    battery = weapons.catalog[1].cost;
    game.press(SDL_SCANCODE_F7);
    const auto random = game.session.random.position();
    game.press(SDL_SCANCODE_J);
    require(weapons.selected() == 1 && game.session.random.position() == random, "Forbidden fallback");
    game.press(SDL_SCANCODE_F2);
    game.press(SDL_SCANCODE_J);
    require(!weapons.selected() && !weapons.reload_ticks(), "Exact battery fallback");
}

void transitions(const std::filesystem::path& dir) {
    Fixture game(dir);
    auto& sim = game.sim;
    auto& player = game.session.player;
    auto& battery = player.condition(SuitSystem::battery);
    game.press(SDL_SCANCODE_F6);
    game.press(SDL_SCANCODE_X);
    game.press(SDL_SCANCODE_F7);
    const auto scan = [&] {
        sim.sonar.update(game.level,sim.pose(),player,game.session.random,sim.sonarVisibility);
    };
    player.condition(SuitSystem::hud) = 0x2000;
    scan();
    require(battery == 0xffff, "Offline instrument consumed scan");
    player.condition(SuitSystem::hud) = 0xffff;
    scan();
    require(battery == 0xcfff, "Pending scan lost in power save");
    scan();
    require(battery == 0xcfff, "Scan repeated");
    sim.key(SDL_SCANCODE_F8,true);
    sim.advance_demo(4);
    sim.key(SDL_SCANCODE_F8,false);
    sim.key(SDL_SCANCODE_W,true);
    sim.key(SDL_SCANCODE_LSHIFT,true);
    for (int i = 0; i < 7; ++i) {
        game.press(SDL_SCANCODE_F1+i);
        sim.advance_demo(4);
        require(int(sim.mode()) == i && player.infrared_active() && sim.movement().longitudinal_speed() < 0,
                "Panel interrupted movement or infrared");
    }
    sim.key(SDL_SCANCODE_W,false);
    sim.key(SDL_SCANCODE_LSHIFT,false);
}

void hit_response(const std::filesystem::path& dir) {
    Helmet helmet(dir,Viewport{});
    for (int i = 0; i < 7; ++i) {
        PlaySession session(dir);
        PlayLevel play(dir,5,{},1,1,session,helmet.shared_bank());
        auto& sim = play.simulation;
        auto& hud = woe_test::attach_hud(play,session,helmet.resources());
        prepare_replay(CampaignReplay::suitHit,session,sim,play.assets.level,0);
        const auto mode = static_cast<HudMode>(i);
        hud.select(mode);
        sim.controls(true,false);
        const auto& shield = session.player.condition(SuitSystem::shield);
        for (std::uint64_t frame = 1; frame <= 250 && shield == 0xffff; ++frame)
            sim.advance(frame * 15620000);
        const bool keep = mode == HudMode::weapons || mode == HudMode::inventory;
        require(shield < 0xffff && sim.mode() == (keep ? mode : HudMode::attack), "005 automatic panel change");
    }
}

void targeting(const std::filesystem::path& dir, int panel) {
    Fixture game(dir);
    auto& sim = game.sim;
    auto& level = game.level;
    game.press(SDL_SCANCODE_F1+panel);
    const auto poses = test_poses("switch");
    require(game.aim(poses[1]) == Interaction::none, "Locked leaf advertised");
    game.press(SDL_SCANCODE_E);
    require(level.doors.state(188) == 0u, "Locked leaf opened");
    require(game.aim({0x4e8000,0x17ffff,0x400}) == Interaction::none, "Outside wall reach");
    require(game.aim(poses[0]) == Interaction::activate, "Switch target");
    const auto initial = level.ground_objects().size();
    level.ground_objects().push_back({{13,78,24},0});
    sim.prepare_shortcuts(&game.profile);
    for (int i = 0; i < 4; ++i) sim.prepare_item_readouts(sim.refreshTargets());
    require(game.hud.state.shortcuts.action == "Activate" && !level.doors.permitted(188) &&
            level.attribute(78,25,3) == 0x97, "Preview committed switch");
    sim.key(SDL_SCANCODE_SPACE,true);
    require(level.doors.permitted(188) && level.attribute(78,25,3) == 0x9a &&
            level.ground_objects().size() == initial+1, "Multiple actions on one press");
    level.update_use(256,false,{},sim.pose());
    sim.key(SDL_SCANCODE_SPACE,true);
    sim.advance(32000000);
    require(level.doors.permitted(188), "Held key repeated the switch");
    sim.key(SDL_SCANCODE_SPACE,false);
    require(game.aim(poses[1]) == Interaction::open, "Door target");
    game.press(SDL_SCANCODE_E);
    require(level.doors.state(188) == 4u, "Door did not start");
    require(game.aim({0x4e8000,0x188000,0xc00}) == Interaction::pickup, "Manual pickup");
    game.press(SDL_SCANCODE_E);
    require(game.session.inventory.count(13) && level.ground_objects().size() == initial, "Pickup not consumed");
    require(game.aim(test_poses("field")[0]) == Interaction::activate, "Field target");
    game.press(SDL_SCANCODE_E);
    require(level.attribute(83,36,3) == 0x54 && level.panels()[28].raw[3] == 8, "Linked field");
    level.update_use(256,false,{},sim.pose());
    const auto mine = game.aim(test_poses("mine-entrance")[0]);
    require(mine == Interaction::use || mine == Interaction::activate, "Message wall");
    game.press(SDL_SCANCODE_E);
    for (int i=0; i<10; ++i) game.hud.advance(16);
    require(!game.hud.state.message.empty(), "Message script");
    const auto message = game.hud.state.message;
    sim.controls(true,true,true);
    for (int i=0; i<64 && !game.hud.state.speaker; ++i) game.hud.advance(16);
    game.press(SDL_SCANCODE_F9);
    game.hud.advance(4);
    require(game.hud.state.message == message && !game.hud.state.speaker, "Previous message key");
    for (int i=0; i<64 && !game.hud.state.speaker; ++i) game.hud.advance(16);
    require(bool(game.hud.state.speaker), "Portrait queue");
    for (const auto& area : game.helmet.resources().sharedAreas)
        if (area.handler == HudAction::previousMessage) game.click(area);
    game.hud.advance(4);
    require(game.hud.state.message == message && !game.hud.state.speaker, "Previous message button");
}

void conversation(const std::filesystem::path& dir) {
    Fixture game(dir);
    const auto& actor = game.level.instances().entities.at(13);
    const auto x = unsigned(actor.x()), y = unsigned(actor.y());
    game.session.scenario->variables[4] = 4;
    require(game.aim({x,y-0x9000,0xc00}) != Interaction::talk, "Speaker behind camera");
    require(game.aim({x,y-0x999a,0x400}) != Interaction::talk, "Speaker outside reach");
    require(game.aim({x,y-0x9000,0x400}) == Interaction::talk, "Speaker not selected");
    require(actor.effect() == 9 && !game.session.inventory.count(9), "Preview transferred card");
    game.press(SDL_SCANCODE_F2);
    game.press(SDL_SCANCODE_E);
    require(game.hud.modal() && actor.effect() == 0xff && game.session.inventory.count(9) == 1 &&
            game.session.scenario->variables[4] == 6, "Conversation transfer");
    game.press(SDL_SCANCODE_F4);
    require(game.sim.mode() == HudMode::attack && game.hud.modal(), "Panel key escaped conversation");
    game.sim.key(SDL_SCANCODE_LCTRL,true);
    for (unsigned i = 0; i < 32 && game.hud.modal(); ++i) game.hud.advance(4096);
    game.sim.advance_demo(4);
    game.sim.key(SDL_SCANCODE_LCTRL,false);
    require(!game.hud.modal() && !game.session.weapons.reload_ticks(), "Conversation dismissal fired");
    game.press(SDL_SCANCODE_F4);
    require(game.sim.mode() == HudMode::inventory && game.session.inventory.count(9) == 1,
            "Inventory unavailable after conversation");
}

void shared_controls(const std::filesystem::path& dir) {
    Fixture game(dir);
    auto& sim = game.sim;
    auto& hud = game.hud;
    const auto& h = game.helmet.resources();
    const auto button = [&](HudAction action) {
        for (const auto& area : h.sharedAreas)
            if (area.handler == action) { game.click(area,true); return; }
        throw std::runtime_error("Missing shared region");
    };
    game.aim(test_poses("switch")[0]);
    sim.controls(true,true,true);
    button(HudAction::use);
    require(!game.level.doors.permitted(188) && !hud.dragging(), "HUD click reached world");
    button(HudAction::nextMode);
    require(sim.mode() == HudMode::attack, "Mouse next");
    button(HudAction::previousMode);
    require(sim.mode() == HudMode::search, "Mouse previous");
    button(HudAction::decreaseContrast);
    require(hud.state.brightness == 75, "Mouse brightness");
    button(HudAction::increaseContrast);
    require(hud.state.brightness == 100, "Mouse brightness restoration");
    button(HudAction::compact);
    require(hud.state.compact, "Compact button");
    game.press(SDL_SCANCODE_K);
    require(!hud.state.compact, "Compact keyboard");
    button(HudAction::infrared);
    sim.advance(32000000);
    require(game.session.player.infrared_active(),"Infrared release");
    game.level.ground_objects().push_back({{13,78,24},0});
    button(HudAction::pickup);
    require(game.session.inventory.count(13) == 1, "Pickup button");
    const auto& actor = game.level.instances().entities.at(13);
    game.session.scenario->variables[4] = 4;
    game.aim({unsigned(actor.x()),unsigned(actor.y()-0x9000),0x400});
    sim.controls(true,true,true);
    button(HudAction::objectEvent);
    require(hud.modal() && game.session.inventory.count(9) && !sim.cursor_active(), "Talk button");
}

void dispenser(const std::filesystem::path& dir) {
    Fixture game(dir);
    game.play.change_level(1,&game.helmet,0);
    for (unsigned i=0; i<32 && game.hud.modal(); ++i) game.hud.advance(4096);
    const CameraPose pose{0x5a8000,0x218000,0x800};
    require(game.aim(pose) == Interaction::pickup && game.level.attribute(89,33,3) == 0x51,
            "Dispenser face and availability");
    const auto size = game.level.ground_objects().size();
    game.press(SDL_SCANCODE_E);
    require(game.session.inventory.count(13) == 1 && game.level.ground_objects().size() == size &&
            game.level.attribute(89,33,3) != 0x51 && game.aim(pose) != Interaction::pickup,
            "Scripted grant or spent prompt");
}

// Level 009 checks cell and scenario flags in +14h, with no wall predicate.
void scripted_items(const std::filesystem::path& dir) {
    Fixture game(dir);
    game.play.change_level(9,&game.helmet,0);
    for (unsigned i=0; i<32 && game.hud.modal(); ++i) game.hud.advance(4096);
    struct Site { unsigned x, y, flag, item; };
    constexpr Site sites[]{{70,45,4,42},{60,66,1,41},{37,66,3,39},{107,114,5,43},{11,109,2,40},{36,81,6,44}};
    for (const auto& site : sites) {
        const auto pose = CameraPose{(site.x<<16)+0x8000,(site.y<<16)+0x8000,0};
        game.sim.relocate(pose,0);
        const auto& flags = game.session.scenario->variables;
        require(game.sim.interaction({}) == Interaction::pickup && !flags[site.flag],
                "Cell pickup needs no wall");
        game.press(SDL_SCANCODE_E);
        require(flags[site.flag] == 1 && game.session.inventory.count(site.item) == 1 &&
                game.sim.interaction({}) != Interaction::pickup, "Scripted cell grant");
    }
}

void progression(const std::filesystem::path& dir) {
    Fixture game(dir);
    game.play.change_level(4,&game.helmet,0);
    for (unsigned i=0; i<32 && game.hud.modal(); ++i) game.hud.advance(4096);
    const CameraPose exit{0x7e8000,0x0d8000,0xc00};
    require(game.aim(exit) == Interaction::use, "Terminal prompt");
    game.press(SDL_SCANCODE_E);
    require(!game.level.requested_level(), "Missing scenario condition ignored");
    game.session.scenario->variables[0] = 5;
    game.level.update_use(256,false,{},exit);
    require(game.aim(exit) == Interaction::use && !game.level.requested_level(), "Exit preview");
    game.press(SDL_SCANCODE_E);
    require(game.level.requested_level() == 5, "Panel 5 exit");

    game.play.change_level(8,&game.helmet,0);
    for (unsigned i=0; i<32 && game.hud.modal(); ++i) game.hud.advance(4096);
    const auto conveyor = test_poses("drift-008").front();
    game.sim.relocate(conveyor,0);
    game.sim.controls(true,true,true);
    game.sim.advance(32000000);
    require(game.sim.pose().x < conveyor.x && game.sim.pose().y == conveyor.y, "HUD froze the conveyor");
}

void legends(const std::filesystem::path& dir) {
    Fixture game(dir);
    auto& sim = game.sim;
    auto& hud = game.hud;
    auto& helmet = game.helmet;
    const auto pose = test_poses("switch")[0];
    game.aim(pose);
    const auto direction = game.play.assets.camera.direction(pose.heading);
    const auto targets = sim.refreshTargets();
    const auto frame = [&](const Bindings* bindings) {
        sim.prepare_shortcuts(bindings);
        sim.prepare_item_readouts(targets);
        helmet.update(game.level,pose,direction,0,128,hud.state);
        return helmet.compose(std::vector<std::uint32_t>(scene_width*scene_height,0));
    };
    const auto changed = [&helmet](const auto& a, const auto& b, int x, int y, int w, int h) {
        const int pitch = helmet.width();
        const int scale = pitch / 320;
        for (int j=y*scale; j<(y+h)*scale; ++j) for (int i=x*scale; i<(x+w)*scale; ++i)
            if (a[pitch*j+i] != b[pitch*j+i]) return true;
        return false;
    };
    for (auto mode : {HudMode::inventory,HudMode::automap}) {
        hud.select(mode);
        for (int i=0; i<40; ++i) hud.advance_instruments(4,game.level,pose);
        const auto classic = Bindings::interactive();
        sim.controls(false,false);
        const auto reference = frame(nullptr);
        require(reference == frame(&classic), "Classic labels changed");
        sim.controls(true,false);
        game.profile = Bindings::modern();
        const auto defaults = frame(&game.profile);
        require(game.profile.assign(12,SDL_SCANCODE_J) && game.profile.assign(48,SDL_SCANCODE_B) &&
                game.profile.assign(17,SDL_SCANCODE_Y) && game.profile.assign(36,SDL_SCANCODE_V), "Rebind");
        const auto custom = frame(&game.profile);
        require(changed(defaults,custom,143,8,90,7), "Prompt key not updated");
        if (mode == HudMode::inventory) {
            require(changed(defaults,custom,180,94,100,7) && changed(defaults,custom,180,108,100,7),
                    "Inventory shortcut not updated");
        } else require(changed(defaults,custom,32,65,58,9), "Scan shortcut not updated");
        helmet.language(Language::spanish);
        const auto localized = frame(&game.profile);
        require(changed(custom,localized,143,8,90,7), "Prompt not translated");
        helmet.language(Language::english);
        game.profile = Bindings::modern();
        require(frame(&game.profile) == defaults, "Restoring controls left stale labels");
    }
}

void panels(Fixture& game) {
    const auto& h = game.helmet.resources();
    auto& sim = game.sim;
    auto& session = game.session;
    auto& state = game.hud.state;
    const auto start = sim.pose();
    sim.controls(true,true,true);
    for (int i=0; i<7; ++i) {
        game.press(SDL_SCANCODE_F1+i);
        require(int(sim.mode()) == i, "F1-F7");
        game.press(SDL_SCANCODE_INSERT);
        require(int(sim.mode()) == (i+1)%7, "Next panel");
        game.press(SDL_SCANCODE_DELETE);
        require(int(sim.mode()) == i, "Previous panel");
    }
    game.press(SDL_SCANCODE_F2);
    for (unsigned i=0; i<7; ++i) {
        game.press(SDL_SCANCODE_1+i);
        require(session.weapons.selected() == i, "Attack number");
    }
    game.press(SDL_SCANCODE_PAGEDOWN);
    require(state.brightness == 95, "Contrast down");
    game.press(SDL_SCANCODE_PAGEUP);
    require(state.brightness == 100, "Contrast up");
    game.press(SDL_SCANCODE_F4);
    for (unsigned i = 0; i < 10; ++i) {
        game.press(SDL_SCANCODE_1+i);
        require(session.inventory.selected() == i, "Slot number");
        game.press(SDL_SCANCODE_RIGHT);
        require(session.inventory.selected() == (i+1)%10, "Slot wrap");
        game.click(h.inventoryAreas.at(i), i%2);
        require(session.inventory.selected() == i, "Slot pointer");
    }
    for (auto key : {SDL_SCANCODE_RETURN, SDL_SCANCODE_Q, SDL_SCANCODE_U}) {
        session.inventory.replace_selected(0x2d);
        game.press(key);
        require(session.inventory.slots()[9] == 0x36, "Use alias");
    }
    for (auto key : {SDL_SCANCODE_D, SDL_SCANCODE_G}) {
        const auto size = game.level.ground_objects().size();
        session.inventory.replace_selected(13);
        game.press(key);
        require(session.inventory.slots()[9] == Inventory::empty &&
                game.level.ground_objects().size() == size+1, "Drop alias");
    }
    for (const auto& area : h.inventoryAreas) {
        if (area.handler == HudAction::dropItem || area.handler == HudAction::useItem) {
            session.inventory.replace_selected(0x2d);
            game.click(area);
            require(session.inventory.slots()[9] == (area.handler == HudAction::useItem ? 0x36 : Inventory::empty),
                    "Inventory button");
        }
    }
    game.press(SDL_SCANCODE_F3);
    for (unsigned i = 0; i < 7; ++i) {
        game.press(SDL_SCANCODE_1+i);
        require(session.weapons.selected() == i, "Weapon number");
        game.press(SDL_SCANCODE_UP);
        require(session.weapons.selected() == (i+6)%7, "Weapon wrap");
        game.click(h.weaponAreas.at(i),i%2);
        require(session.weapons.selected() == i, "Weapon pointer");
    }
    game.press(SDL_SCANCODE_F5);
    for (unsigned i = 0; i < 8; ++i) {
        game.press(SDL_SCANCODE_1+i);
        require(state.selectedSystem == i, "System number");
        game.press(SDL_SCANCODE_DOWN);
        require(state.selectedSystem == (i+1)%8, "System wrap");
        game.click(h.systemAreas.at(i),i%2);
        require(state.selectedSystem == i, "System pointer");
    }
    sim.advance(16000000);
    require(sim.elapsed_ticks() && !session.weapons.reload_ticks() && start.x == sim.pose().x &&
            start.y == sim.pose().y && start.heading == sim.pose().heading, "HUD froze game or moved player");
}

void automap(Fixture& game) {
    auto& sim = game.sim;
    auto& state = game.hud.state;
    game.press(SDL_SCANCODE_F6);
    sim.relocate({0x408000,0x408000,0},0);
    sim.controls(true,true,true);
    for (auto key : {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN}) {
        game.press(key);
        require(state.mapOrigin.has_value(), "Pan ignored");
        const auto first = *state.mapOrigin;
        game.press(key);
        require(first != *state.mapOrigin, "Pan direction");
        game.press(SDL_SCANCODE_HOME);
        require(!state.mapOrigin, "Map centre");
    }
    game.press(SDL_SCANCODE_M);
    require(state.mapMarks[0] == HudPoint{64,64}, "Map mark");
    game.press(SDL_SCANCODE_C);
    require(!state.mapMarks[0], "Clear marks");
    game.press(SDL_SCANCODE_KP_PLUS);
    require(sim.sonar.radius() == 2, "Increase radius");
    game.press(SDL_SCANCODE_KP_MINUS);
    require(sim.sonar.radius() == 1, "Decrease radius");
    auto& battery = game.session.player.condition(SuitSystem::battery);
    const auto charge = battery;
    game.press(SDL_SCANCODE_X);
    const auto sample = [&] {
        sim.sonar.update(game.level,sim.pose(),game.session.player,game.session.random,sim.sonarVisibility);
    };
    sample();
    require(battery == charge - 0x3000, "Scan energy");
    for (const auto& area : game.helmet.resources().mapAreas) {
        state.mapOrigin = HudPoint{32,32};
        const auto before = state.mapOrigin;
        if (area.handler == HudAction::clear) game.press(SDL_SCANCODE_M);
        if (area.handler == HudAction::mark) game.press(SDL_SCANCODE_C);
        game.click(area,true);
        switch (area.handler) {
        case HudAction::centre: require(!state.mapOrigin,"Pointer centre"); break;
        case HudAction::clear: require(!state.mapMarks[0],"Pointer clear"); break;
        case HudAction::mark: require(bool(state.mapMarks[0]),"Pointer mark"); break;
        case HudAction::radius: require(sim.sonar.radius() == 2,"Pointer radius"); break;
        case HudAction::scan:
            sample();
            require(battery == charge - 0x6000,"Pointer scan");
            break;
        default: require(state.mapOrigin != before,"Pointer pan"); break;
        }
    }
}
}

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    for (bool modern : {true,false})
        for (bool frame : {true,false})
            for (bool custom : {true,false}) permissions(argv[1],modern,frame,custom);
    Fixture game(argv[1]);
    panels(game);
    automap(game);
    for (bool modern : {true,false}) held_trigger(argv[1],modern);
    transitions(argv[1]);
    hit_response(argv[1]);
    for (int i = 0; i < 7; ++i) targeting(argv[1],i);
    conversation(argv[1]);
    shared_controls(argv[1]);
    dispenser(argv[1]);
    scripted_items(argv[1]);
    progression(argv[1]);
    legends(argv[1]);
    std::cout << "Instrument and contextual effects verified\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
