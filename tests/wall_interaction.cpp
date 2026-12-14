#include "test_check.h"
#include "app/play_input.h"
#include "app/test_poses.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"

#include <cstdint>
#include <exception>
#include <iostream>
#include <utility>

namespace {
using namespace woe;
using woe_test::require;

UseTargets target(LevelRenderer& scene, CameraPose pose, int x, int y, unsigned side) {
    scene.render(pose);
    auto targets = scene.use_targets();
    require(targets.wall && targets.wall->x == x && targets.wall->y == y && targets.wall->face == side,
          "Wrong center wall or face");
    return targets;
}

void replay(const char* root) {
    auto assets = LevelAssets::load(root);
    auto& level = assets.level;
    LevelRenderer scene(assets, 2);
    const auto switches = test_poses("switch"), fields = test_poses("field"), controls = test_poses("controls");
    const auto button = switches.at(0);
    const auto wall = target(scene,button,78,25,2);
    require(!wall.door, "Unexpected door at remote switch");
    const auto& panels = level.doors.panels();
    const auto before = scene.render(button);
    PlaySession session(root);
    PlaySimulation sim(button,level,assets.camera,session,assets.items,assets.actors);
    std::uint64_t now = 0;
    sim.reset(now);
    const auto press = [&](UseTargets targets) {
        sim.set_use_targets(std::move(targets));
        sim.key(SDL_SCANCODE_SPACE,true);
        sim.advance(now += 16000000); // One four-tick update.
        sim.key(SDL_SCANCODE_SPACE,false);
    };
    const auto wait = [&] {
        for (int i=0; i<64; ++i) level.update_interaction(4,false,{});
    };

    // The projected panel and wall are independently available to the host.
    press({188,wall.wall});
    require(level.attribute(78,25,3)==0x97 && level.doors.state(188)==0u, "Locked door leaked Space");
    press(wall);
    require(level.attribute(78,25,3)==0x9a && panels[188].raw[3]==0x02 &&
          level.doors.state(188)==0u && level.attribute(72,22,9)==0x80, "Remote unlock differs from DOS");
    const auto after = scene.render(button);
    require(after.hits[128].slot != before.hits[128].slot && after.pixels != before.pixels, "Stale A3 rendering");
    press(wall);
    require(level.attribute(78,25,3)==0x9a, "Script repeated before key cooldown");
    sim.relocate(switches.at(1),now);
    scene.render(sim.pose());
    const auto door = scene.use_targets();
    require(door.door == 188, "Remote door inspection pose");
    press(door);
    require(level.doors.state(188)==4u && level.attribute(78,25,3)==0x9a, "Unlocked door priority");

    wait();
    press(target(scene,{0x4e8000,0x1a8000,0xc00},78,25,1));
    require(level.attribute(78,25,3)==0x9a, "Switch accepted opposite face");
    wait();
    scene.render(CameraPose{0x4e8000,0x17ffff,0x400});
    require(!scene.use_targets().wall,"Wall beyond one cell accepted");
    press(target(scene,{0x4e8000,0x180000,0x400},78,25,2));
    require(level.attribute(78,25,3)==0x97 && panels[188].raw[3]==0x82, "Inclusive reach or relock failed");

    wait();
    const auto field = target(scene,fields.at(0),83,36,3);
    press(field);
    require(level.attribute(83,36,3)==0x54, "Field control appearance");
    const auto checkField = [&](unsigned flags, unsigned a9) {
        for (unsigned i=28; i<=36; ++i) {
            const auto& r = panels[i].raw;
            require(r[3]==flags && r[8]==0 && level.attribute(r[0],r[1],9)==a9, "Field collision chain");
            if (flags==8) require(panels[i].slot()==0xa4, "Disabled field texture");
        }
    };
    checkField(8,0);
    wait();
    checkField(8,0);
    press(field);
    checkField(0x88,0x20);

    unsigned waypoint = 0;
    for (auto point : {std::pair{101,17},std::pair{110,26},std::pair{113,5}}) {
        wait();
        const auto [x,y] = point;
        sim.relocate(controls.at(waypoint++),now);
        require(panels[180].raw[3]==0x82, "Cumulative door unlocked early");
        press(target(scene,sim.pose(),x,y,3));
        require(level.attribute(x,y,3)==0xa4, "Control did not latch");
        for (int i=0; i<16; ++i) level.update_interaction(4,false,{});
    }
    require(panels[180].raw[3]==0x02 && level.doors.state(180)==0u, "Cumulative remote unlock differs from DOS");

    sim.relocate(controls.at(waypoint),now);
    scene.render(sim.pose());
    require(scene.door_target()==180, "Cumulative door inspection pose");
    press(scene.use_targets());
    require(level.doors.state(180)==4u, "Third control failed to release the projected door");

    // A wall that needs an access identifier has no ordinary Space action.
    wait();
    press(target(scene,{0x758000,0x498000,0xc00},117,72,1));
    require(level.attribute(117,72,3)==0x56 && (panels[14].raw[3]&0x80), "Space bypassed access condition");

    wait();
    require(level.update_interaction(4,true,wall), "05h use acknowledgement missing");
    require(!level.requested_level(), "05h requested a transition");
    wait();
    const auto exit = target(scene,{0x048000,0x018000,0xc00},4,0,1);
    require(!level.update_interaction(4,true,exit), "09h fabricated a 05h acknowledgement");
    require(level.requested_level()==1, "Level 000 exit did not request 001");
    auto next = LevelAssets::load(root,*level.requested_level());
    const auto arrival = next.level.start_pose();
    require(arrival.x == 0x68200 && arrival.y == 0x7e8200 && arrival.heading == 0xe1a,
          "Level 001 arrival differs from DOS");
    LevelRenderer nextScene(next,1);
    auto frame = nextScene.render();
    require(frame.hits[128].kind != 0 && !next.level.requested_level(), "Cannot enter level 001");
}
}

int main(int argc, char** argv) try {
    if (argc != 2) return 2;
    replay(argv[1]);
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
