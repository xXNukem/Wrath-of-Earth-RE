#include "app/demo.h"
#include "app/game_audio.h"
#include "app/preferences.h"
#include "localization/art.h"
#include "localization/captions.h"
#include "localization/catalog.h"
#include "localization/font.h"
#include "render/hud_canvas.h"
#include "resources/dos_data.h"
#include "resources/hud_resources.h"
#include "resources/item_catalog.h"
#include "resources/level_data.h"
#include "resources/rsc_archive.h"
#include "resources/sound.h"
#include "resources/weapon_catalog.h"
#include "test_check.h"
#include <vortex/core/graphics/pixel_canvas.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace woe;
using namespace woe::localization;
using woe_test::require;
using Path = std::filesystem::path;

void preferences(const Path& file) {
    Preferences p;
    p.select(Language::spanish);
    require(p.subtitles,"Spanish subtitle default");
    p.subtitles=false;
    p.store(file);
    Preferences q;
    require(q.load(file) && q.language==p.language && !q.subtitles,"Language persistence");
    std::ifstream input(file);
    std::string line, legacy;
    while (std::getline(input,line) && line!="es 0") legacy+=line+"\n";
    input.close();
    legacy[3]='2';
    std::ofstream(file)<<legacy;
    require(q.load(file) && q.language==Language::spanish && q.subtitles,"WOE2 locale migration");
    legacy[3]='3';
    std::ofstream(file)<<legacy<<"es 1";
    require(q.load(file) && !q.dynamicLighting && q.subtitles,"WOE3 lighting migration");
    for (auto invalid:{"fr 1","es 2","en","en 1 extra"}) {
        auto extended=legacy;
        extended[3]='3';
        std::ofstream(file)<<extended<<invalid;
        require(!q.load(file) && q.language==Language::spanish && q.subtitles,"Invalid language data");
    }
    q.select(Language::english);
    require(!q.subtitles,"English subtitle default");
    std::filesystem::remove(file);
}

void audio() {
    SoundBank bank;
    const auto a=Sound::warning('0','7'), b=Sound::warning('1','1');
    for (auto sound : {a,b}) {
        bank.first[{sound.kind,sound.key}] = bank.samples.size();
        bank.samples.emplace_back().pcm.resize(801,0.5f);
    }
    GameAudio game(std::move(bank));
    std::array<float,SoundBank::block> block{};
    require(game.play(a) && !game.current_voice(),"Premature subtitle");
    game.render(block.data(),1);
    require(game.current_voice()==a.key && game.play(b),"SPC caption admission");
    game.render(block.data(),block.size()-1);
    require(game.current_voice()==a.key,"Pending DMA block ignored");
    game.render(block.data(),block.size());
    require(game.current_voice()==b.key && !game.play(a),"SPC lock");
    game.pause(true);
    game.render(block.data(),block.size());
    game.pause(false);
    for (int i=0;i<2;++i) game.render(block.data(),block.size());
    require(game.current_voice()==b.key,"Caption ended early");
    game.render(block.data(),block.size());
    require(!game.current_voice(),"Stale caption after SPC");
    require(game.play(a),"SPC restart");
    game.render(block.data(),1);
    game.volume(10,10,true);
    require(!game.current_voice(),"Stale caption on menu entry");
}

struct Audit {
    const HudResources& hud;
    std::set<std::string_view> found;
    unsigned count{};
    void check(const Text& original,int width) {
        const auto* e=entry(original);
        require(e && !e->spanish.empty(),"Missing DOS translation");
        found.insert(e->id);
        ++count;
        const auto run=HudCanvas::textRun(hud,original);
        if (run.width()>width) throw std::runtime_error(std::string(e->id)+" exceeds "+std::to_string(width));
        require(run.height(8,5)<=140,"Too many lines");
        require(&translate(Language::english,original)==&original,"English changed");
    }
};

void game_text(Audit& audit,RscArchive& archive,const Path& exe) {
    const auto& hud=audit.hud;
    for (const auto& text:hud.modeNames) audit.check(text,110);
    for (const auto& text:hud.systemNames) audit.check(text,87);
    for (const auto& text:hud.weaponHeadings) audit.check(text,72);
    for (const auto& text:hud.lockStatus) audit.check(text,40);
    for (const auto& text:hud.armingStatus) audit.check(text,40);
    for (const auto& text:{hud.modeLabel,hud.friendlyLabel,hud.hostileLabel,hud.emptySlot,
                           hud.countdownLabel,hud.radiusLabel}) audit.check(text,48);
    for (unsigned i:{1,3,5}) audit.check(hud.mapCommands[i],36);
    for (unsigned i:{1,3}) audit.check(hud.inventoryCommands[i],42);
    for (const auto& weapon:load_weapon_catalog(exe)) {
        audit.check(weapon.nameGlyphs,120);
        for (unsigned i:{1,3}) audit.check(weapon.fieldGlyphs[i],52);
    }
    const auto items=ItemCatalog::load(archive,exe);
    for (unsigned i=0;i<items.count;++i) {
        audit.check(items.items[i].name,120);
        audit.check(items.pickup_text(i),276);
    }
    for (const auto& text:{items.ecmReady,items.ecmLow,items.ecmDrained,items.ecmDestroyed,
                           items.mineArmed,items.launcherArmed}) audit.check(text,276);
    std::ifstream file(exe,std::ios::binary);
    Text fs(0x1685);
    file.seekg(dos_data::fs_base);
    require(bool(file.read(reinterpret_cast<char*>(fs.data()),fs.size())),"Guide table");
    for (unsigned i=0;i<16;++i) {
        const auto address=dos_data::word(fs,0x577+i*8);
        require(address<fs.size(),"Guide pointer");
        const auto start=fs.begin()+address;
        audit.check({start,std::find(start,fs.end(),255)},111);
    }
}

void levels(Audit& audit,RscArchive& archive,const Path& root) {
    Captions es,en;
    unsigned records=0,places=0,voices=0;
    const auto caption_fits = [&](const Text& text) {
        const auto run=hud_run(audit.hud,text);
        for (const bool panel : {false,true}) {
            const vortex::TextLayout box{0,panel ? 172 : 0,panel ? 7 : 8,panel ? 136 : 248,
                                         panel ? 240 : 80,vortex::TextWrap::words,5};
            require(run.layout(box,[](auto,int,int){}).fits,"Subtitle overflow");
        }
    };
    for (unsigned n=0;n<12;++n) {
        const auto level=LevelData::load(archive,n,std::filesystem::file_size(root/"WOE.LIB"));
        const auto map=level.map_legend();
        audit.check(map.title,207);
        for (const auto& place:map.places) {
            audit.check(place.name,128);
            ++places;
        }
        const auto script=level.script_stream();
        const auto table=dos_data::word(script,0x16);
        if (table) {
            require(table<script.size(),"Invalid directory");
            std::size_t next=dos_data::word(script,table);
            for (std::size_t p=table;next<table;p+=2) {
                require(next==dos_data::word(script,p) && next+2<table,"Text directory gap");
                const auto first=script.begin()+next+2;
                const auto end=std::find(first,script.begin()+table,255);
                require(end!=script.begin()+table,"Unterminated line");
                audit.check({first,end},262);
                next=std::size_t(end-script.begin())+1;
                ++records;
            }
        }
        for (const auto& res:archive.entries()) {
            if (res.name.size()!=6 || res.name.substr(2)!=".SPC") continue;
            const auto key=sound_key(res.name[0],res.name[1]);
            const auto& caption=es.get(Language::spanish,key,level);
            require(!caption.empty(),"Missing Spanish caption");
            if (n==0) {
                caption_fits(caption);
                ++voices;
            }
            const auto& english=en.get(Language::english,key,level);
            if (n==11) {
                require(!english.empty(),"Missing English caption");
                caption_fits(english);
            }
        }
    }
    require(records==87 && voices==100,"Resource inventory changed");
    std::cout<<records<<" scenario records, 12 titles, "<<places<<" map labels, "<<voices<<" SPC\n";
}

void validate(const Path& root) {
    RscArchive archive(root/"WOE.RSC");
    const auto exe=root/"WOE.EXE";
    auto hud=HudResources::load(archive,exe);
    auto translated=hud;
    translated.language=Language::spanish;
    DemoGuide english(archive,hud,exe), spanish(archive,translated,exe);
    unsigned sounds=0, localizedSounds=0;
    english.onSound=[&](Sound) { ++sounds; };
    spanish.onSound=[&](Sound) { ++localizedSounds; };
    unsigned seen=0;
    for (unsigned tick=0;tick<180000;++tick) {
        const auto running=english.tick();
        require(running==spanish.tick() && english.page()==spanish.page() && sounds==localizedSounds,
                "Guide timing or sound changed");
        if (!running) break;
        seen |= 1u<<spanish.page();
    }
    require(seen==0xffff && !spanish.tick(),"Guide did not finish");
    hud.language=Language::spanish;
    const Text unknown{0xfc,0,0xfe};
    require(&translate(hud.language,unknown)==&unknown,"Unsafe fallback");
    auto accents=encode("ÁÉÍÓÚÑÜ¿¡");
    require(accents==encode("áéíóúñü¿¡") && accents.size()==9,"Font coverage");
    const auto setup=archive.read("N_SETUP.DRV",0,0x442d);
    require(menu_run(setup,"áéíóúñü¿¡").count()==9,"Menu UTF-8");
    std::set<std::string_view> ids,spc;
    for (const auto& e:entries()) {
        require(ids.insert(e.id).second,"Duplicate ID");
        if (!e.voice.empty()) require(spc.insert(e.voice).second,"Duplicate SPC");
    }
    std::vector<std::uint8_t> badge(96*54);
    vortex::IndexedCanvas card({0,0,96,54},badge);
    card.piece(hud.bank.pieces.at(39),0,0);
    const auto original=badge;
    hud.language=Language::english;
    security_card(hud,card,0,0);
    require(original==badge,"English access card changed");
    hud.language=Language::spanish;
    security_card(hud,card,0,0);
    require(original!=badge,"Untranslated access card");
    for (unsigned i=0;i<badge.size();++i) {
        const auto x=i%96, y=i/96;
        if (x<27 || x>57 || y<21 || y>33 || (x>=54 && y>=28))
            require(original[i]==badge[i],"Changed the card frame, issuer or level");
    }

    Audit audit{hud,{},0};
    game_text(audit,archive,exe);
    levels(audit,archive,root);
    require(audit.found==ids && spc.size()==86,"Orphan translation");
    for (bool credits:{false,true}) require(!scroll(archive,credits).empty(),"Missing scroll");
    for (const auto& profile:{Bindings::interactive(),Bindings::modern()}) {
        for (std::size_t i=0; i<profile.count(); ++i) {
            const auto description=ui(hud.language,profile.description(i));
            require(description!=profile.description(i),"Untranslated action");
            const auto row=description+"  "+ui(hud.language,profile.name(i));
            if (menu_run(setup,row).width()>215) throw std::runtime_error("Too wide "+row);
        }
    }
    std::cout<<audit.count<<" fields, "<<ids.size()<<" distinct translations\n";
}
}

int main(int argc,char** argv) try {
    if (argc!=2) return 1;
    preferences("localization-test.cfg");
    audio();
    validate(argv[1]);
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
