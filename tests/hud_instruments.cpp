#include "test_check.h"
#include "reference_digest.h"
#include "render/hud_instruments.h"
#include "player/inventory.h"
#include "render/level_assets.h"
#include "resources/rsc_archive.h"
#include "world/projectiles.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using woe_test::expect_rejection;
using woe_test::require;

void check_bounds(const woe::HudResources& resources, const woe::LevelAssets& assets,
                  const woe::WeaponState& weapons) {
    using namespace woe;
    HudInstruments instruments;
    HudReadouts state;
    auto pose = assets.level.start_pose();
    auto direction = assets.camera.direction(pose.heading);
    std::array<std::uint32_t, 256> palette{};
    const std::vector<std::uint32_t> background(320 * 240);
    auto layer = background;
    const auto draw = [&](unsigned tick) {
        instruments.update(resources, assets.level, pose, direction, 0, tick, state, palette, background, layer);
    };
    const auto open_panels = [&] {
        instruments.reset();
        for (unsigned tick = 0; tick <= 160; tick += 4) draw(tick);
    };

    state.message = {0x80};
    for (int attempt = 0; attempt < 2; ++attempt) {
        expect_rejection<std::out_of_range>([&] { draw(0); }, "Invalid glyph cached as displayed");
    }
    state.message = {0, 1};
    draw(0);
    state.speaker = HudReadouts::Speaker{0, 1};
    state.face = std::array<int, 2>{-1, 0};
    expect_rejection<std::out_of_range>([&] { draw(4); }, "Invalid portrait eyes");
    state.face = std::array<int, 2>{0, 7};
    expect_rejection<std::out_of_range>([&] { draw(4); }, "Invalid portrait mouth");
    state.face = std::array<int, 2>{0, 0};
    draw(4);

    constexpr int high = std::numeric_limits<int>::max();
    state = {};
    state.contact = HudContact{high, 27, false};
    open_panels();
    const auto noContact = layer;
    state.contact = HudContact{100, 27, false};
    state.sceneRowOffset = high;
    draw(160);
    require(layer == noContact, "Offscreen contact wrote pixels");

    state = {};
    state.mode = HudMode::systems;
    state.selectedSystem = 512;
    expect_rejection<std::out_of_range>(open_panels, "Invalid system diagram");

    state = {};
    state.mode = HudMode::attack;
    state.weapons = &weapons;
    WeaponSight sight;
    sight.selection = weapons.selected();
    state.sight = &sight;
    sight.candidate = SightCandidate{1, 100, 0, true};
    expect_rejection<std::invalid_argument>(open_panels, "Invalid contact depth");
    sight.candidate.reset();
    sight.column = high;
    expect_rejection<std::invalid_argument>(open_panels, "Invalid contact column");
    sight.column = 128;
    sight.locks[0] = SightCandidate{1, 100, 0x20000, true};
    state.sceneRowOffset = high;
    pose.x = 0x80000000u;
    open_panels();
    direction.dy = std::numeric_limits<std::int32_t>::min();
    expect_rejection<std::invalid_argument>(open_panels, "Invalid radar direction");
}
}

int main(int argc,char** argv) try {
    if (argc<3 || argc>5) return 2;
    const std::filesystem::path dir=argv[1];
    const std::string fixture=argv[2];
    woe::RscArchive archive(dir/"WOE.RSC");
    const auto h=woe::HudResources::load(archive,dir/"WOE.EXE");
    const auto assets=woe::LevelAssets::load(dir);
    auto pose=assets.level.start_pose();
    const auto forward=[&]{return assets.camera.direction(pose.heading);};
    woe::PlayerState player(dir/"WOE.EXE");
    woe::WeaponState weapons(dir/"WOE.EXE");
    if (fixture == "bounds") {
        check_bounds(h, assets, weapons);
        return 0;
    }
    woe::Sonar sonar;
    woe::HudReadouts inputs;
    inputs.player=&player;
    inputs.sonar=&sonar;
    inputs.cursor=woe::HudPoint{160,120};
    std::vector<std::uint8_t> explored(128*256);
    if (argc==5) {
        std::ifstream dump(argv[4],std::ios::binary);
        dump.seekg(0x267d22);
        require(bool(dump.read(reinterpret_cast<char*>(explored.data()),explored.size())),"Incomplete DOS exploration plane");
        inputs.exploredCell=[&](unsigned x,unsigned y){return explored[256*y+x];};
        inputs.explorationRevision=1;
    }
    std::array<std::uint32_t,256> palette;
    for (unsigned i=0;i<256;++i) palette[i]=i;
    std::vector<std::uint32_t> bg(320*240,256), layer=bg;
    woe::HudInstruments instruments;
    const auto update = [&](unsigned tick, std::vector<std::uint32_t>& target) {
        instruments.update(h, assets.level, pose, forward(), 0, tick, inputs, palette, bg, target);
    };
    if (fixture=="map" || fixture=="map-app" || fixture=="map-north") inputs.mode=woe::HudMode::automap;
    if (fixture=="map-north" || fixture=="search-north") pose={0x4f8000,0x038000,1024};
    // IM-016D north/complete.gs. Last eligible type-4 node has center 100,
    // depth 851968 and flags 60h. The following two nodes have bit zero set.
    if (fixture=="search-north") inputs.contact=woe::HudContact{100,7,false};
    if (fixture=="dos009" || fixture=="dos011" || fixture=="map") {
        // Original full-scale inputs from GS:A610/A61E/98DA and condenser selection at FS:50C3.
        inputs.weapons=&weapons;
        inputs.player=&player;
        inputs.sonar=&sonar;
        if (fixture=="dos011") {
            pose={0x4f8000,0x018000,3072};
            for (char c:std::string("MINE ENTRANCE LOCKED")) inputs.message.push_back(c==' '?253:c-'A');
        }
        if (fixture=="dos009") inputs.contact=woe::HudContact{189,6,false};
        const unsigned end=fixture=="dos011"?128:160;
        for (unsigned tick=0;tick<=end;tick+=4) update(tick, layer);
    } else if (fixture=="module" || fixture=="empty-selection" || fixture=="artifact" ||
               fixture=="artifact-two" || fixture=="artifact-one" || fixture=="empty-inventory" || fixture=="dropped") {
        woe::Inventory inventory;
        inputs.mode=woe::HudMode::inventory;
        inputs.inventory=&inventory;
        inputs.items=&assets.items;
        if (fixture!="empty-inventory") {
            unsigned id=13;
            if (fixture=="artifact" || fixture=="dropped") id=0x2d;
            if (fixture=="artifact-two") id=0x36;
            if (fixture=="artifact-one") id=0x37;
            inventory.insert(id);
        }
        if (fixture=="empty-selection" || fixture=="dropped") inventory.select(1);
        if (fixture=="dropped") {
            inputs.groundItem=13;
            inputs.pickupHint=true;
        }
        for (unsigned tick=0;tick<=160;tick+=4) update(tick, layer);
    } else if (fixture=="systems") {
        inputs.mode=woe::HudMode::systems;
        inputs.selectedSystem=7;
        inputs.cursor.reset();
        player.condition(woe::SuitSystem::battery)=0x5100;
        for (unsigned tick=0;tick<=160;tick+=4) update(tick, layer);
        // F5 DOSBox-X capture, FS:5329=14 and GS:A61E=5100h. 256 denotes
        // untouched backdrop. The three crops include the opaque zero/edge pixels.
        require(woe_test::hud_digest(layer, 24,23,126,133)==0xe7ac00e6deffb4cbULL,"DOS system labels");
        require(woe_test::hud_digest(layer, 216,63,224,129)==0x8a69dfaf23d869f5ULL,"DOS system gauge");
        require(woe_test::hud_digest(layer, 142,37,310,139)==0x4924a3f11cbfc6c4ULL,"DOS suit diagram");
        if (argc==3) {
            inputs.randomByte=[] { return std::uint8_t(255); };
            for (unsigned i=0;i<8;++i) {
                inputs.selectedSystem=i;
                player.condition(static_cast<woe::SuitSystem>(i))=i<<13;
                update(164+i*4, layer);
                const auto color=h.gauge_colors[i>>1];
                require(layer[(127-8*i)*320+218]==color,"selected system fill height");
                require(layer[(126-8*i)*320+218]!=color,"selected system did not clear old fill");
            }
            return 0;
        }
    } else if (fixture=="faults") {
        woe::HudPanelPlayback playback;
        inputs.playback=&playback;
        std::size_t draws=0;
        const auto bytes=archive.read("N_SETUP.DRV",0xd623,1024);
        inputs.randomByte=[&]{return bytes.at(++draws);};
        for (int i=0;i<40;++i) playback.advance(h,inputs,4,assets.level,pose,1);
        player.condition(woe::SuitSystem::hud)=0x8000;
        const int drift[]={1,0,127};
        for (int i=0;i<3;++i) {
            playback.advance(h,inputs,4,assets.level,pose,1);
            update(164+i*4, layer);update(164+i*4, layer);
            require(draws==unsigned(5*(i+1)) && playback.drift()==unsigned(drift[i]),"DOS damaged frame RNG");
            if (!i) require(playback.shown(1) && playback.shown(2) && !playback.shown(3) &&
                            !playback.shown(8),"DOS controller cutoff");
        }
        player.condition(woe::SuitSystem::hud)=0x2000;
        for (int i=0;i<32;++i) playback.advance(h,inputs,4,assets.level,pose,1);
        require(draws==15 && !playback.shown(1) && playback.height(3)==1,"offline HUD");
        return 0;
    } else if (fixture=="portrait") {
        inputs.speaker=woe::HudReadouts::Speaker{5,1};
        unsigned n=0;
        inputs.randomByte=[&]() {return std::array<std::uint8_t,3>{7,1,128}.at(n++);};
        update(0, layer);update(24, layer);
        require(n==0,"Portrait advanced early");
        update(25, layer);
        require(n==3,"Portrait random draws");
    } else if (fixture=="transition") {
        inputs.cursor=woe::HudPoint{175,70};
        inputs.mode=woe::HudMode::automap;
        inputs.mapMarks[0]=woe::HudPoint{33,123};
        inputs.weapons=&weapons;
        inputs.message={0,1,2};
        inputs.speaker=woe::HudReadouts::Speaker{1,1};
        inputs.randomByte=[] { return std::uint8_t(128); };
        update(0, layer);
        require(layer[35*320+96]==256,"Panel skipped startup");
        for (unsigned tick=4;tick<=128;tick+=4) update(tick, layer);
        require(layer[28*320+96]!=256 || layer[35*320+96]==1,"Automap never opened");
        inputs={};
        inputs.cursor=woe::HudPoint{160,120};
        instruments.reset();
        for (unsigned tick=0;tick<=128;tick+=4) update(tick, layer);
        woe::HudInstruments clean;
        auto expected=bg;
        for (unsigned tick=0;tick<=128;tick+=4)
            clean.update(h,assets.level,pose,forward(),0,tick,inputs,palette,bg,expected);
        require(layer==expected,"Dirty HUD reset leaves stale pixels");
        inputs.cursor=woe::HudPoint{160,70};
        update(132, layer);
        inputs.cursor=woe::HudPoint{270,40};
        update(136, layer);
        inputs.cursor.reset();
        update(140, layer);
        require(layer[70*320+160]==expected[70*320+160],"Cursor damaged the compass");
        require(layer[40*320+270]==expected[40*320+270],"Cursor damaged the map");
        const auto underCursor=layer;
        for (const auto& region:h.cursor_regions) {
            const int x=(region.left+region.right)/2,y=(region.top+region.bottom)/2;
            inputs.cursor=woe::HudPoint{x,y};
            update(140, layer);
            for (int j=0;j<16;++j) for (int i=0;i<16;++i) {
                const auto n=(y-7+j)*320+x-7+i;
                const auto ink=h.cursors[region.cursor][16*j+i];
                require(layer[n]==(ink?ink:underCursor[n]),"Cursor key, hotspot or atlas order");
            }
        }
        inputs.cursor.reset();
        update(140, layer);
        require(layer==underCursor,"Cursor left stale pixels");
        inputs.weapons=&weapons;
        update(144, layer);
        const auto gaugeFrame=layer;
        update(144, layer);
        require(layer==gaugeFrame,"Presentation advanced a gauge twice at the same tick");
        inputs.mode=woe::HudMode::automap;
        for (unsigned tick=148;tick<=300;tick+=4) update(tick, layer);
        require(layer[35*320+96]==1 && layer[80*320+132]!=3,"Mode transition left search instruments");
    } else if (fixture=="search-app" || fixture=="map-app" || fixture=="search-north" || fixture=="map-north") {
        inputs.weapons=&weapons;
        inputs.shades=&assets.shade_tables;
        for (unsigned tick=0;tick<=128;tick+=4) update(tick, layer);
    }
    else throw std::runtime_error("Unknown HUD test fixture");
    if (argc==3) return 0;
    std::ofstream out(argv[3],std::ios::binary);
    for (auto n:layer) {out.put(char(n&255));out.put(char(n>>8));}
    out.close();
    return out ? 0 : 1;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
