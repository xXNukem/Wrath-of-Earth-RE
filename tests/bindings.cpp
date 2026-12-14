#include "app/bindings.h"
#include "app/play_input.h"
#include "geometry/camera.h"
#include "resources/actor_catalog.h"
#include "resources/hud_resources.h"
#include "resources/rsc_archive.h"
#include "resources/texture_library.h"
#include "test_check.h"
#include "world/level.h"

#include <SDL3/SDL.h>
#include <vortex/input/sdl_input.h>

#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
using namespace woe;
using woe_test::require;

std::size_t row(int logical) {
    const Bindings defaults;
    for (std::size_t i = 0; i < defaults.size(); ++i)
        if (defaults.code(i) == logical) return i;
    throw std::runtime_error("Missing default action");
}

Bindings profile() {
    Bindings bindings;
    require(bindings.valid(), "Invalid default profile");
    for (std::size_t i = 0; i < bindings.size(); ++i) {
        require(*bindings.label(i) && !bindings.name(i).empty(), "Empty control description");
        require(bindings.action(bindings.code(i)) == bindings.code(i), "Changed logical control");
    }
    const auto forward = row(SDL_SCANCODE_W);
    for (int bad : {-1, 0, int(SDL_SCANCODE_RESERVED), int(SDL_SCANCODE_COUNT), Bindings::mouse(6)})
        require(!bindings.assign(forward, bad), "Unsupported control accepted");
    require(!bindings.assign(bindings.size(), SDL_SCANCODE_E), "Invalid row accepted");
    require(bindings.assign(forward, SDL_SCANCODE_A) && bindings.action(SDL_SCANCODE_W) == SDL_SCANCODE_A,
            "Conflict lost strafe");
    require(bindings.assign(forward, Bindings::mouse(SDL_BUTTON_LEFT)) &&
            bindings.action(SDL_SCANCODE_A) == Bindings::mouse(SDL_BUTTON_LEFT), "Conflict lost HUD click");
    require(bindings.assign(row(SDL_SCANCODE_F4), SDL_SCANCODE_I) &&
            bindings.action(SDL_SCANCODE_F4) == SDL_SCANCODE_UNKNOWN, "Old binding survived");
    require(bindings.assign(row(SDL_SCANCODE_ESCAPE), Bindings::mouse(SDL_BUTTON_X1)) &&
            bindings.assign(row(SDL_SCANCODE_BACKSPACE), SDL_SCANCODE_B) && bindings.valid(), "Menu keys");
    return bindings;
}

// DOSBox-X, WOE.EXE 21D3h and 22C8h-242Ch. The movement table uses
// the ordinal of the region, which differs from the cursor graphic ID.
void classic_visor(PlaySimulation& simulation, HudSession& hud) {
    const auto start = simulation.pose();
    const auto check = [&](int x, int y, int strafe, int turn) {
        simulation.relocate(start, 0);
        const auto cursor = hud.state.cursor.value();
        simulation.pointer(float(x - cursor[0]), float(y - cursor[1]));
        simulation.button(1);
        require(hud.dragging(), "Visor press ignored");
        simulation.advance(16000000);
        const auto words = simulation.movement().speeds();
        require(words[1] == strafe && words[2] == turn, "Visor movement differs from DOS");
        require((simulation.pose().heading != start.heading) == (turn != 0), "Visor turn");
        simulation.button(129);
        require(!hud.dragging(), "Visor release ignored");
        simulation.advance(32000000);
        require(!simulation.movement().speeds()[2], "Visor kept turning after release");
    };
    check(256, 110, 0, -528);
    check(64, 110, 0, 495);
    check(256, 50, 0, -528);
    check(64, 50, 0, 495);
    check(256, 150, 6006, 0);
    check(64, 150, -5841, 0);
    check(150, 50, 0, 0);
    check(150, 150, 0, 0);
    check(150, 110, 0, 0);
    for (int x : {64, 256}) {
        simulation.pointer(float(x - hud.state.cursor.value()[0]), 0);
        simulation.button(2);
        require(!hud.dragging(), "Secondary button started movement");
        simulation.button(130);
    }
    simulation.button(1);
    simulation.pointer(900, 800);
    require(hud.state.cursor == HudPoint{287,171}, "Drag extended beyond visor");
    simulation.button(130);
    require(hud.dragging(), "Right release cancelled left drag");
    simulation.pointer(-900, -800);
    require(hud.state.cursor == HudPoint{32,8}, "Drag left visor");
    simulation.button(129);
    simulation.replay_legacy_controls();
    check(256, 110, 0, 0);
    simulation.controls(false, false);
    check(256, 110, 0, -528);
    simulation.relocate(start, 0);
}

void modern_profile() {
    auto modern = Bindings::modern();
    const auto classic = Bindings::interactive();
    require(modern.valid() && modern.is_modern() && !classic.is_modern(), "Control schemes");
    for (std::size_t i = 0; i < modern.size(); ++i)
        require(*modern.description(i) && !modern.name(i).empty(), "Modern control label");
    require(modern.action(SDL_SCANCODE_E) == SDL_SCANCODE_SPACE &&
            modern.action(SDL_SCANCODE_Q) == SDL_SCANCODE_U &&
            modern.action(SDL_SCANCODE_G) == SDL_SCANCODE_G &&
            modern.action(SDL_SCANCODE_X) == SDL_SCANCODE_X &&
            modern.action(SDL_SCANCODE_F10) == SDL_SCANCODE_BACKSPACE &&
            modern.action(SDL_SCANCODE_F11) == SDL_SCANCODE_F10, "Modern actions");
    const auto left = Bindings::mouse(SDL_BUTTON_LEFT);
    const auto right = Bindings::mouse(SDL_BUTTON_RIGHT);
    require(modern.action(left) == SDL_SCANCODE_LCTRL && modern.action(right) == right, "Mouse defaults");
    require(modern.assign(row(SDL_SCANCODE_W), right) && modern.action(SDL_SCANCODE_W) == right &&
            modern.action(right) == SDL_SCANCODE_W && classic.action(right) == right &&
            classic.action(left) == left && Bindings::modern().action(right) == right, "Independent profiles");
}

void modern_input(vortex::input::SDLInput& input, PlaySimulation& sim, PlaySession& session, HudSession& hud) {
    auto bindings = Bindings::modern();
    const auto now = SDL_GetTicksNS() + 1000000000;
    const auto start = sim.pose();
    const auto cursor = hud.state.cursor.value();
    sim.reset(now);
    const auto motion = [&](float dx, float dy, Uint64 offset = 0) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = input.windowId();
        event.motion.timestamp = now + offset;
        event.motion.xrel = dx;
        event.motion.yrel = dy;
        require(SDL_PushEvent(&event), "Relative movement");
    };
    const auto button = [&](Uint8 id, bool down) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID = input.windowId();
        event.button.timestamp = now;
        event.button.button = id;
        require(SDL_PushEvent(&event), "Modern mouse button");
    };
    const auto pump = [&](float scale = 0.25f, float sensitivity = 2) {
        require(update_play_input(input, sim, false, scale, scale, &bindings, sensitivity) == InputResult::ready,
                "Modern input");
    };
    for (bool split : {false, true}) {
        sim.relocate(start, now);
        for (int i = 0; i < 32; ++i) {
            motion(0.25f, 42, Uint64(i) * 4000000);
            if (split) pump();
        }
        pump();
        sim.advance(now + 128000000);
        require(sim.pose().heading == ((start.heading - 16u) & 4095u) && !hud.state.cursor,
                "Fractional camera motion depends on FPS");
    }
    sim.relocate(start, now);
    motion(-8, -200);
    pump(1, 0.5f);
    sim.advance(now + 16000000);
    require(sim.pose().heading == ((start.heading + 4u) & 4095u), "Camera sensitivity");
    sim.relocate(start, now);
    hud.select(HudMode::systems);
    hud.state.selectedSystem = 3;
    motion(300, 0);
    button(SDL_BUTTON_RIGHT, true);
    motion(float(40 - cursor[0]) * 2, float(29 - cursor[1]) * 2);
    button(SDL_BUTTON_LEFT, true);
    button(SDL_BUTTON_LEFT, false);
    pump();
    require(hud.state.cursor == HudPoint{40,29} && !hud.state.selectedSystem, "Instrument click");
    hud.select(HudMode::attack);
    button(SDL_BUTTON_LEFT, true);
    button(SDL_BUTTON_RIGHT, false);
    pump();
    sim.advance(now + 16000000);
    require(!hud.state.cursor && !session.weapons.reload_ticks() && sim.pose().heading == start.heading,
            "Cursor exit leaked a shot or rotation");
    sim.reset(now);
    button(SDL_BUTTON_LEFT, false);
    button(SDL_BUTTON_LEFT, true);
    pump();
    require(session.weapons.reload_ticks(), "Left button failed to fire in attack mode");
    button(SDL_BUTTON_RIGHT, true);
    button(SDL_BUTTON_LEFT, false);
    button(SDL_BUTTON_RIGHT, false);
    pump();
    session.weapons.advance(1000);
    sim.advance(now + 16000000);
    require(!session.weapons.reload_ticks() && !hud.state.cursor, "Fire latched on cursor entry");

    sim.reset(now);
    hud.select(HudMode::inventory);
    require(session.inventory.insert(13), "Missing inventory space");
    session.inventory.select(0);
    sim.key(SDL_SCANCODE_D, true);
    sim.advance(now + 16000000);
    require(sim.movement().speeds()[1] > 0 && session.inventory.count(13), "Inventory consumed strafe");
    sim.key(static_cast<SDL_Scancode>(bindings.action(SDL_SCANCODE_G)), true);
    require(!session.inventory.count(13), "Modern drop command");
    sim.reset(now);
    hud.select(HudMode::automap);
    sim.key(SDL_SCANCODE_S, true);
    sim.advance(now + 16000000);
    require(sim.movement().longitudinal_speed() > 0, "Map consumed back");
    sim.reset(now);
    sim.key(SDL_SCANCODE_W, true);
    sim.key(SDL_SCANCODE_LSHIFT, true);
    button(SDL_BUTTON_RIGHT, true);
    button(SDL_BUTTON_LEFT, true);
    SDL_Event lost{};
    lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    lost.window.windowID = input.windowId();
    require(SDL_PushEvent(&lost), "Focus loss");
    motion(900, 0);
    pump();
    require(!hud.state.cursor && !sim.cursor_active() && !input.ready(), "Focus retained HUD capture");
    pump();
    require(input.ready(), "Modern input recovery");
    const auto focusPose = sim.pose();
    hud.select(HudMode::attack);
    sim.advance(SDL_GetTicksNS() + 32000000);
    require(sim.pose().heading == focusPose.heading && sim.pose().x == focusPose.x &&
            sim.pose().y == focusPose.y && !session.weapons.reload_ticks(), "Resumed held input");
    const auto key = [&](SDL_Scancode code, bool down, bool repeat = false) {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.windowID = input.windowId();
        event.key.timestamp = now;
        event.key.scancode = code;
        event.key.repeat = repeat;
        require(SDL_PushEvent(&event), "Instrument key");
    };
    const auto press = [&](SDL_Scancode code) {
        key(code,true);
        key(code,false);
    };
    sim.reset(now);
    hud.select(HudMode::systems);
    hud.state.selectedSystem = 5;
    key(SDL_SCANCODE_W,true);
    key(SDL_SCANCODE_D,true);
    motion(180, 0);
    key(SDL_SCANCODE_TAB,true);
    key(SDL_SCANCODE_TAB,true,true);
    key(SDL_SCANCODE_TAB,false);
    button(SDL_BUTTON_RIGHT,true);
    button(SDL_BUTTON_RIGHT,false);
    pump();
    require(sim.pinned() && hud.state.cursor && !hud.state.selectedSystem, "Pinned right click");
    press(SDL_SCANCODE_F4);
    press(SDL_SCANCODE_0);
    press(SDL_SCANCODE_RIGHT);
    pump();
    require(session.inventory.selected() == 0, "Inventory wrap in pinned mode");
    session.inventory.replace_selected(13);
    key(SDL_SCANCODE_D,false);
    key(SDL_SCANCODE_W,false);
    pump();
    sim.advance(now + 16000000);
    require(!sim.movement().speeds()[1] && !sim.movement().longitudinal_speed() &&
            session.inventory.count(13) && sim.pose().heading == focusPose.heading, "Held movement leaked");
    press(SDL_SCANCODE_D);
    button(SDL_BUTTON_LEFT,true);
    press(SDL_SCANCODE_TAB);
    button(SDL_BUTTON_LEFT,false);
    pump();
    require(!session.inventory.count(13) && !sim.cursor_active() && !session.weapons.reload_ticks(),
            "Inventory drop or stray trigger");
    require(bindings.assign(18,SDL_SCANCODE_B) && bindings.assign(57,SDL_SCANCODE_W), "Rebind HUD");
    press(SDL_SCANCODE_TAB);
    pump();
    require(!sim.cursor_active(), "Stale toggle");
    button(SDL_BUTTON_RIGHT,true);
    press(SDL_SCANCODE_B);
    button(SDL_BUTTON_RIGHT,false);
    press(SDL_SCANCODE_W);
    pump();
    require(sim.pinned() && session.inventory.selected() == 1, "Hold to pinned or contextual W");
    press(SDL_SCANCODE_B);
    button(SDL_BUTTON_LEFT,true);
    button(SDL_BUTTON_LEFT,false);
    pump();
    require(!sim.cursor_active() && !session.weapons.reload_ticks(), "Inventory allowed mouse fire");
    press(SDL_SCANCODE_F1);
    button(SDL_BUTTON_LEFT,true);
    pump();
    sim.advance(now + 48000000);
    require(!session.weapons.reload_ticks() && sim.mode() == HudMode::search, "SEARCH allowed held mouse fire");
    button(SDL_BUTTON_LEFT,false);
    press(SDL_SCANCODE_F2);
    button(SDL_BUTTON_LEFT,true);
    button(SDL_BUTTON_LEFT,false);
    pump();
    require(session.weapons.reload_ticks() && sim.mode() == HudMode::attack, "ATTACK blocked mouse fire");
    sim.controls(false, false);
    require(hud.state.cursor == HudPoint{40,29}, "Classic cursor lost on profile switch");
}

void queued_input(const std::filesystem::path& directory) {
    const auto bindings = profile();
    RscArchive archive(directory / "WOE.RSC");
    TextureLibrary textures(directory / "WOE.LIB");
    auto level = Level::load(archive, 0, textures.size());
    const auto camera = CameraProjection::load(archive);
    const auto exe = directory / "WOE.EXE";
    const auto items = ItemCatalog::load(archive, exe);
    const auto actors = ActorCatalog::load(exe);
    PlaySession session(directory, 2);
    require(session.player.difficulty() == 2, "Difficulty ignored");
    PlaySimulation simulation(level.start_pose(), level, camera, session, items, actors);
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Bindings", 64, 64, 0), SDL_DestroyWindow);
    require(bool(window), "Missing dummy window");
    vortex::input::SDLInput input(window.get(), {}, 0);
    const auto pump = [&] { return update_play_input(input, simulation, false, 1, 1, &bindings); };
    const auto capture = [&] {
        require(pump() == InputResult::ready && !input.ready(), "Context guard");
        require(pump() == InputResult::ready && input.ready(), "Context recovery");
    };
    capture();
    constexpr Uint64 ms = 1000000;
    const auto now = SDL_GetTicksNS() + 1000 * ms;
    simulation.reset(now);
    const auto key = [&](SDL_Scancode code, Uint64 time, bool repeat = false) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.windowID = input.windowId();
        event.key.scancode = code;
        event.key.timestamp = now + time * ms;
        event.key.repeat = repeat;
        require(SDL_PushEvent(&event), "Keyboard event");
    };
    const auto button = [&](Uint8 id, Uint64 time) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.windowID = input.windowId();
        event.button.timestamp = now + time * ms;
        event.button.button = id;
        require(SDL_PushEvent(&event), "Mouse event");
    };
    const auto resources = HudResources::load(archive, exe);
    HudSession hud(resources, session.random, session.player, simulation.sonar, archive);
    simulation.attach_hud(hud);
    require(simulation.modal(), "Missing briefing");
    key(SDL_SCANCODE_B, 34);
    require(pump() == InputResult::ready, "Modal key leaked to pause");
    for (unsigned i = 0; i < 8192 && hud.modal(); ++i) {
        hud.dismiss();
        hud.advance(1);
    }
    require(!hud.modal(), "Briefing did not finish");
    simulation.reset(now);
    const auto start = simulation.pose();
    button(SDL_BUTTON_LEFT, 1);
    key(SDL_SCANCODE_B, 5, true);
    button(SDL_BUTTON_X1, 16);
    key(SDL_SCANCODE_B, 60);
    require(pump() == InputResult::menu && simulation.elapsed_ticks() == 4, "Mouse menu boundary or repeat");
    const auto moved = simulation.pose();
    require(moved.x != start.x || moved.y != start.y, "Mouse-bound movement ignored");

    input.releaseRelativeMouse();
    input.invalidateContext();
    capture();
    simulation.reset(now);
    key(SDL_SCANCODE_ESCAPE, 1);
    key(SDL_SCANCODE_B, 32);
    require(pump() == InputResult::pause, "Unbound Escape or custom pause");
    require(moved.x == simulation.pose().x && moved.y == simulation.pose().y, "Mouse retained on resume");

    input.invalidateContext();
    capture();
    simulation.reset(now);
    key(SDL_SCANCODE_F4, 36);
    require(pump() == InputResult::ready && hud.state.mode != HudMode::inventory, "Old HUD key remained");
    key(SDL_SCANCODE_I, 37);
    require(pump() == InputResult::ready && hud.state.mode == HudMode::inventory, "Inventory binding");
    SDL_Event lost{};
    lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    lost.window.windowID = input.windowId();
    require(SDL_PushEvent(&lost), "Focus event");
    key(SDL_SCANCODE_B, 40);
    capture();
    classic_visor(simulation, hud);
    modern_profile();
    modern_input(input, simulation, session, hud);
}
}

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    require(SDL_Init(SDL_INIT_VIDEO), "Dummy video initialization");
    struct Video { ~Video() { SDL_Quit(); } } video;
    queued_input(argv[1]);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
