#include "test_check.h"
#include "app/play_input.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "player/collision.h"

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace woe;
using woe_test::require;

void synthetic() {
    // The head is after its child in storage. The low nibble selects the mode.
    LevelDoors doors({{{11,10,1,0x42,0,0,255,1,0}}, {{10,10,1,2,0,0,0,255,0}},
                      {{2,3,0,0x80,0,0,255,255,0}}, {{0,0,0,0x88,0,0,255,255,0}},
                      {{3,3,0,6,0,0,255,255,0}}});
    require(!doors.use(2) && !doors.activate_cell(2,3), "locked door opened");
    require(!doors.use(3) && !doors.state(4), "ordinary panel accepted");
    require(doors.use(0) && !doors.use(1), "linked child activation");
    auto delta = doors.displacement(1);
    require(delta.x == 4 && delta.y == 0, "lateral split");
    doors.update(29,0,0);
    require(doors.state(1) == 4u, "early update");
    doors.update(6,0,0);
    doors.update(26,0,0);
    require(doors.state(0) == 8u, "carried excess PIT ticks");
    doors.update(64,0,0);
    require(doors.state(0) == 12u, "multiple steps in one DOS update");
    for (int i=0; i<5; ++i) doors.update(30,0,0);
    doors.update(30,12,11); // Only the child is in range.
    require(doors.state(0) == 32u && doors.passage(11,10,0x97) == 0x67, "open diagonal passage");
    doors.update(30,13,11);
    require(doors.state(1) == 0x9cu && doors.passage(11,10,0x97) == 0x97, "reblock on close");
    require(doors.activate_cell(11,10) && doors.state(1) == 28u, "cell activation during close");
    doors.update(30,13,11);
    require(doors.state(0) == 32u, "reopen from current phase");
}

void shared_passage(const char* root) {
    auto assets = LevelAssets::load(root,10);
    auto& level = assets.level;
    const auto pose = level.start_pose();
    level.initialize_script(pose);
    require(level.doors.use(115), "00A head 115");
    for (unsigned i=0; i<7; ++i) level.doors.update(30,2,24);
    require(level.attribute(117,27,9) == 0x10, "00A passive opening");
    const UseTargets target{{},WallTarget{0,23,3},{}};
    level.use_from_pointer(target,pose);
    require(level.attribute(0,23,3) == 41 && level.attribute(117,27,9) == 0x50, "00A live A9 lock");
    level.use_from_pointer(target,pose);
    require(level.attribute(0,23,3) == 40 && level.attribute(117,27,9) == 0, "00A live A9 unlock");
}

void shared_panel(const char* root) {
    auto assets = LevelAssets::load(root,10);
    auto& doors = assets.level.doors;
    const auto& panels = doors.panels();
    require(panels.at(98).next() == 220 && panels.at(99).next() == 220, "00A shared leaf");
    const auto& panel = panels.at(220).raw;
    require(panel[0] == 117 && panel[1] == 27 && panel[3] == 0xc8, "00A attachment identity");
    require(doors.use(98), "00A head 98");
    for (unsigned i=0; i<7; ++i) doors.update(30,117,27);
    require(panel[8] == 0x20 && assets.level.attribute(117,27,9) == 0x10, "00A linked travel");
    require(doors.use(99) && panel[8] == 0x24, "2EBBh must add four to shared phase");
}

void replay(const char* root) {
    auto assets = LevelAssets::load(root);
    auto& level = assets.level;
    const CameraPose near{0x128000,0x398000,0xc00};
    LevelRenderer scene(assets,1);
    scene.render(CameraPose{near.x,near.y,0x400});
    require(!scene.door_target(), "door behind player selected");
    scene.render(CameraPose{near.x,near.y+0x10000,near.heading});
    require(!scene.door_target(), "distant door selected");
    scene.render(near);
    require(scene.door_target() == 50u, "DOS center target");
    PlaySession session(root);
    PlaySimulation sim(near,level,assets.camera,session,assets.items,assets.actors);
    sim.reset(0);
    sim.set_door_target(scene.door_target());
    sim.key(SDL_SCANCODE_SPACE,true);
    sim.advance(16000000); // Four PIT ticks.
    sim.key(SDL_SCANCODE_SPACE,false);
    auto snapshot = [&](unsigned phase, unsigned a9) {
        for (auto index : {50u,51u}) {
            require(level.doors.state(index) == phase, "DOS +08 mismatch");
            require(level.attribute(18+index-50,56,9) == a9, "DOS A9 mismatch");
            const auto displacement = level.doors.displacement(index);
            require(displacement.x == 0 && displacement.y == (phase & 63), "vertical split");
        }
    };
    snapshot(4,0x80);
    for (unsigned phase = 8; phase <= 32; phase += 4) {
        level.doors.update(phase == 8 ? 26 : 30,18,57);
        snapshot(phase,phase == 32 ? 0x50 : 0x80);
    }
    for (int i=0; i<2; ++i) {
        level.doors.update(30,18,57);
        snapshot(32,0x50);
    }
    auto movement = [&] {
        CameraPose pose{near.x,0x394000,near.heading};
        move_player_axis(level,true,pose.y,pose.x,-0x400);
        return pose.y;
    };
    require(movement() == 0x393c00, "open door blocked player");
    for (unsigned travel=28; travel; travel-=4) {
        level.doors.update(30,18,59);
        snapshot(0x80|travel,0x80);
    }
    require(movement() == 0x394000, "closing door allowed passage");
    level.doors.update(30,18,59);
    snapshot(0,0x80);
}

void check_step(const LevelAssets& assets, CameraPose start, int dx, int dy) {
    PlayerMotion player(start);
    MotionInput input;
    input.forward = true;
    player.update(input, 0, assets.level, assets.camera);
    const auto end = player.pose();
    if (end.x != start.x + dx || end.y != start.y + dy)
        throw std::runtime_error("Door step mismatch at " + std::to_string(start.x) + "," +
                                 std::to_string(start.y) + " heading " + std::to_string(start.heading));
}

void passage_cycle(LevelAssets& assets, unsigned first, unsigned last, unsigned row) {
    auto& level = assets.level;
    const unsigned y = row << 16;
    const int lastX = 18 + int(last - first);
    auto check_phase = [&](unsigned phase) {
        const bool open = phase == 0x20;
        const int advance = open ? 0x400 : 0;
        for (unsigned leaf = first; leaf <= last; ++leaf) {
            const unsigned col = 18 + leaf - first;
            require(level.doors.state(leaf) == phase, "linked phase");
            require(level.attribute(col, row, 9) == (open ? 0x50 : 0x80), "live door terrain");
            const unsigned x = (col << 16) + 0x8000;
            check_step(assets, {x,y-0x7000,0x400}, 0, 0x400);
            check_step(assets, {x,y-0x6c00,0x400}, 0, advance);
            check_step(assets, {x,y+0x16800,0xc00}, 0, -advance);
        }
        // At the last reachable axial position, the oblique step slides along the face.
        check_step(assets, {0x128000,y-0x6c00,0x200}, 0x400, advance);
        // One increment closer, the second axis depends on which coordinate DOS tried first.
        check_step(assets, {0x128000,y-0x6800,0x1ff}, 0x400, advance);
        check_step(assets, {0x128000,y-0x6800,0x200}, advance, advance);
    };
    check_phase(0);
    require(level.doors.use(last), "could not open from the last leaf");
    check_phase(4);
    for (unsigned phase = 8; phase <= 32; phase += 4) {
        level.doors.update(30, 18, row);
        check_phase(phase);
    }

    PlayerMotion crossing({0x128000,y-0x6c00,0x400});
    MotionInput forward;
    forward.forward = true;
    for (unsigned i = 0; i < 116; ++i) {
        crossing.update(forward, 0, level, assets.camera);
        const auto p = crossing.pose();
        level.doors.update(30, p.x >> 16, p.y >> 16);
    }
    require(crossing.pose().y == y+0x16400, "crossing the open doorway");
    // The jamb vetoes the first of 12 forward steps. The 17 strafe steps still run.
    PlayerMotion jamb({0x126000,y-0x6c00,0x400});
    forward.strafeRight = true;
    jamb.update(forward, 64, level, assets.camera);
    require(jamb.pose().x == 0x12a400 && jamb.pose().y == y-0x6c00, "slide along open jamb");
    level.doors.update(30, lastX+1, row+1); // Only the last leaf is within one cell.
    check_phase(0x20);
    level.doors.update(30, lastX+2, row+1);
    check_phase(0x9c);
    for (unsigned phase = 0x98; phase >= 0x84; phase -= 4) {
        level.doors.update(30, 18, row);
        check_phase(phase);
        check_step(assets, {0x128000,y+0x8000,0x400}, 0, 0);
    }
    level.doors.update(30, 18, row);
    check_phase(0);
}

void diagonal_passage(LevelAssets& assets, unsigned leaf, unsigned cx, unsigned cy,
                      unsigned storedA9) {
    auto& level = assets.level;
    auto check = [&](bool open) {
        require(level.attribute(cx,cy,9) == (open ? storedA9-0x30 : storedA9), "diagonal A9");
        // With the positive transverse endpoint at 58, DOS tests [7,58] inclusively.
        for (unsigned t : {6u,7u,58u,59u}) {
            const unsigned u = storedA9 == 0xa0 ? 63-t : t;
            const int axis = int(u << 10) - 0x6c00;
            const int delta = open || t == 6 || t == 59 ? 0x400 : 0;
            check_step(assets, {(cx<<16)+axis,(cy<<16)+0x8400,0}, delta, 0);
            check_step(assets, {(cx<<16)+0x8400,(cy<<16)+axis,0x400}, 0, delta);
        }
    };
    check(false);
    require(level.doors.use(leaf), "diagonal door activation");
    for (unsigned i = 0; i < 7; ++i) level.doors.update(30,cx,cy);
    check(true);
    level.doors.update(30,cx+2,cy);
    check(false);
}
}
int main(int argc,char** argv) try {
    if (argc == 1) synthetic();
    else if (argc == 3 && std::string(argv[2]) == "collision") {
        auto assets = LevelAssets::load(argv[1]);
        passage_cycle(assets,50,51,56);
        passage_cycle(assets,78,78,64);
        diagonal_passage(assets,105,38,105,0x90);
        diagonal_passage(assets,139,62,90,0xa0);
        check_step(assets, {0x219800,0x6c8000,0x1ff}, 0, 0);
        check_step(assets, {0x219800,0x6c8000,0x200}, 0, 0x400);
    }
    else { replay(argv[1]); shared_panel(argv[1]); shared_passage(argv[1]); }
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
