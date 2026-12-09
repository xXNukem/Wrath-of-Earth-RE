#include "render/hud_instruments.h"
#include "render/level_assets.h"
#include "resources/rsc_archive.h"
#include <fstream>
#include <iostream>

namespace {
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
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
    woe::HudReadouts inputs;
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
    auto update=[&](unsigned t){instruments.update(h,assets.level,pose,forward(),0,t,inputs,palette,bg,layer);};
    if (fixture=="map" || fixture=="map-app" || fixture=="map-north") inputs.mode=woe::HudMode::automap;
    if (fixture=="map-north" || fixture=="search-north") pose={0x4f8000,0x038000,1024};
    // IM-016D north/complete.gs. Last eligible type-4 node has center 100,
    // depth 851968 and flags 60h. The following two nodes have bit zero set.
    if (fixture=="search-north") inputs.contact=woe::HudContact{100,7,false};
    if (fixture=="dos009" || fixture=="dos011" || fixture=="map") {
        // Original full-scale inputs from GS:A610/A61E/98DA and unselected slot at FS:50C3.
        inputs.selectedCharge=inputs.powerA61E=inputs.suitA610=inputs.vitality98DA=65535;
        inputs.scanRadius=1;
        if (fixture=="dos011") {
            pose={0x4f8000,0x018000,3072};
            for (char c:std::string("MINE ENTRANCE LOCKED")) inputs.message.push_back(c==' '?253:c-'A');
        }
        if (fixture=="dos009") inputs.contact=woe::HudContact{189,6,false};
        const unsigned end=fixture=="dos011"?128:160;
        for (unsigned tick=0;tick<=end;tick+=4) update(tick);
    } else if (fixture=="portrait") {
        inputs.speaker=woe::HudReadouts::Speaker{5,1};
        unsigned n=0;
        inputs.randomByte=[&]() {return std::array<std::uint8_t,3>{7,1,128}.at(n++);};
        update(0);update(24);
        require(n==0,"Portrait advanced early");
        update(25);
        require(n==3,"Portrait random draws");
    } else if (fixture=="transition") {
        inputs.cursor=woe::HudPoint{175,70};
        inputs.mode=woe::HudMode::automap;
        inputs.mapMarks[0]=woe::HudPoint{33,123};
        inputs.selectedCharge=65535;
        inputs.message={0,1,2};
        inputs.speaker=woe::HudReadouts::Speaker{1,1};
        inputs.randomByte=[] { return std::uint8_t(128); };
        update(0);
        require(layer[35*320+96]==256,"Panel skipped startup");
        for (unsigned tick=4;tick<=128;tick+=4) update(tick);
        require(layer[28*320+96]!=256 || layer[35*320+96]==1,"Automap never opened");
        inputs={};
        inputs.cursor=woe::HudPoint{160,120};
        instruments.reset();
        for (unsigned tick=0;tick<=128;tick+=4) update(tick);
        woe::HudInstruments clean;
        auto expected=bg;
        for (unsigned tick=0;tick<=128;tick+=4)
            clean.update(h,assets.level,pose,forward(),0,tick,inputs,palette,bg,expected);
        require(layer==expected,"Dirty HUD reset leaves stale pixels");
        inputs.cursor=woe::HudPoint{160,70};
        update(132);
        inputs.cursor=woe::HudPoint{270,40};
        update(136);
        inputs.cursor.reset();
        update(140);
        require(layer[70*320+160]==expected[70*320+160],"Cursor damaged the compass");
        require(layer[40*320+270]==expected[40*320+270],"Cursor damaged the map");
        const auto underCursor=layer;
        for (const auto& region:h.cursor_regions) {
            const int x=(region.left+region.right)/2,y=(region.top+region.bottom)/2;
            inputs.cursor=woe::HudPoint{x,y};
            update(140);
            for (int j=0;j<16;++j) for (int i=0;i<16;++i) {
                const auto n=(y-7+j)*320+x-7+i;
                const auto ink=h.cursors[region.cursor][16*j+i];
                require(layer[n]==(ink?ink:underCursor[n]),"Cursor key, hotspot or atlas order");
            }
        }
        inputs.cursor.reset();
        update(140);
        require(layer==underCursor,"Cursor left stale pixels");
        inputs.selectedCharge=0xffff;
        update(144);
        const auto gaugeFrame=layer;
        update(144);
        require(layer==gaugeFrame,"Presentation advanced a gauge twice at the same tick");
        inputs.mode=woe::HudMode::automap;
        for (unsigned tick=148;tick<=300;tick+=4) update(tick);
        require(layer[35*320+96]==1 && layer[80*320+132]!=3,"Mode transition left search instruments");
    } else if (fixture=="search-app" || fixture=="map-app" || fixture=="search-north" || fixture=="map-north") {
        for (unsigned tick=0;tick<=128;tick+=4) update(tick);
    }
    else throw std::runtime_error("Unknown HUD test fixture");
    if (argc==3) return 0;
    std::ofstream out(argv[3],std::ios::binary);
    for (auto n:layer) {out.put(char(n&255));out.put(char(n>>8));}
    return out?0:1;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
