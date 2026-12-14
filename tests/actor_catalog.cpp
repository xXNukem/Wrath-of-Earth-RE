#include "test_check.h"
#include "reference_digest.h"
#include "resources/actor_catalog.h"
#include "resources/game_random.h"
#include "resources/rsc_archive.h"
#include "world/level.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <set>
#include <stdexcept>

namespace {
using namespace woe;
using woe_test::require;

// File-order fingerprints include the unresolved byte +0Ch, padding and every initial timer.
using woe_test::fingerprint;

struct Reference {
    unsigned placements, allies, profiles;
    std::uint64_t recordsHash, profilesHash;
};
constexpr Reference dos[]={
    {278, 2, 6, 0x9bdf06a540a3a065ULL, 0x5cabc6e75f6cf72aULL},
    {243, 41, 7, 0x95aed585d5118c3bULL, 0x0749e767ae01ec4aULL},
    {141, 2, 7, 0xb7f11ac6bde53e69ULL, 0x9891ea1ea4ca36bfULL},
    {116, 1, 6, 0xc10955c8059ca583ULL, 0x667cb421a485dd52ULL},
    {118, 0, 5, 0x071c7aed1262b5d4ULL, 0xedfbc3a8157d94e1ULL},
    {295, 0, 6, 0xe859276888d35fc5ULL, 0x6c9face277810db6ULL},
    {258, 5, 7, 0xa59fab73d524fbd8ULL, 0x1a9295634af8b659ULL},
    {166, 4, 5, 0x4efb8f05f8868996ULL, 0x45b849c2f25d91b1ULL},
    {346, 70, 8, 0x78e55f5e43501a48ULL, 0xd34f87cbdbea2d3fULL},
    {218, 0, 4, 0xe0d7b124b22c3aedULL, 0xdf2d2a53bf01e356ULL},
    {231, 0, 5, 0xbd1e2ce927263c3dULL, 0xb69dff9fd994b7dbULL},
    {62, 0, 3, 0x2523d9a33ae4e46cULL, 0xae9e6a3ab12fd172ULL}
};

// FNV-1a of all row-major indexed frames captured in the IM-024A bank extraction.
constexpr std::array<std::uint64_t,12> bankHashes{
    0x18f9009303aa005dULL, 0x426bf4fa8a99db11ULL, 0x184283a6ae2eb05bULL, 0x4b8dd1cee098ba43ULL,
    0xbf21e3c6f1fe16caULL, 0xbf07e974d491acf3ULL, 0xf66b837a46d1ccffULL, 0x59b14473d022070bULL,
    0x39ec9590fdb48be8ULL, 0x25d19c9e027035a9ULL, 0x0f99987cf153fdf6ULL, 0x0b06263c2ee42c12ULL};

void check_sequences(const EntitySpriteInstance& original, std::size_t bankSize) {
    for (unsigned state : {0,1,2,3,8,9,10,11,12,13}) {
        auto actor=original;
        actor.raw[15]=state;
        actor.raw[17]=0; // Start a sequence in the test fixture.
        const bool walk=state==1 || state==2, attack=state==3;
        const unsigned views=original.direction_selector()==1 ? 8 : 1;
        const unsigned idle=original.raw[11], steps=original.raw[9];
        const unsigned count=attack ? original.raw[10] : walk ? steps : idle;
        const unsigned first=original.base()+views*(attack ? idle+steps : walk ? idle : 0);
        const auto frames=actor.current_frames();
        require(frames.first==first && frames.count==count &&
                frames.directional==(views==8 && !attack),"Profile sequence layout");
        for (unsigned phase=0;phase<std::max(1u,count);++phase) {
            require(actor.group()==phase,"Profile animation phase");
            if (count || (!attack && !walk))
                require(first+(phase+1)*(attack ? 1u : views)<=bankSize,"All views in bank");
            actor.advance_animation(attack,!attack);
            require(actor.group()==phase,"Independent action and motion clocks");
            actor.advance_animation(!attack,attack);
        }
        require(actor.group()==(attack ? std::max(1u,count) : 0),"Cycle wrap or action terminator");
    }
    auto actor=original;
    const unsigned views=actor.direction_selector()==1 ? 8 : 1;
    const unsigned first=(actor.raw[11]+actor.raw[9])*views+actor.raw[10];
    actor.raw[15]=4;
    actor.raw[17]=0;
    for (unsigned phase=0;phase<=actor.state4_limit();++phase) {
        if (phase==actor.state4_limit()) {
            actor.raw[15]=5;
            actor.raw[17]=0;
        }
        const auto frames=actor.current_frames();
        const unsigned image = frames.first + actor.group();
        require(!frames.directional && image==actor.base()+(views==8 ? (first+phase)&255 : first+phase) &&
                image<bankSize,"Original death sequence and persistent corpse fit level bank");
        actor.advance_animation(false,true);
    }
}

void check_random(const std::filesystem::path& path) {
    GameRandom gameplay(path), direction(path,RandomTable::actorHeading);
    require(!gameplay.position() && !direction.position(),"Original seeds");
    require(gameplay.next()==0xfd && direction.next()==0xfb && direction.next()==0xda,
            "First DOS bytes in independent tables");
    for (unsigned i=2;i<1023;++i) direction.next();
    require(direction.next()==0xa8 && direction.position()==0 && gameplay.position()==1 &&
            gameplay.next()==0xd9,"Independent wraparound");
}

void check_actor(const Level& level,const ActorCatalog& catalog) {
    // Measured Subducator in 005 at (11,93). The executable's profile is keyed by 0097h.
    const auto& original=level.actor(54);
    const auto& profile=catalog.profile(5,original.base());
    require(profile.sprite_base()==0x97 && profile.action_frame()==2 && profile.contact_class()==0,
            "Subducator descriptor");
    require(original.cell_x()==11 && original.cell_y()==93 && original.flags()==0 &&
            original.movement_repeats()==3 && original.vitality()==30 && original.attack_selector()==7 &&
            original.carried_item()==0xff && original.state4_limit()==6,"Subducator attributes");
    auto actor=original;
    for (const auto state : {0,1,2,3,10}) {
        actor.raw[0x0f]=static_cast<std::uint8_t>(state);
        const auto frames=actor.current_frames();
        const bool walking=state==1 || state==2;
        require(frames.first==(walking ? 0xa7 : state==3 ? 0xb7 : 0x97) &&
                frames.count==(state==3 ? 4u : 2u) && frames.directional==(state!=3),
                "Stored animation layout");
    }
    actor.raw[0x16]=0x23; actor.raw[0x17]=0x01;
    actor.raw[0x18]=0x56; actor.raw[0x19]=0x04;
    actor.raw[0x1c]=0xef; actor.raw[0x1d]=0xcd;
    actor.raw[0x1e]=0xab; actor.raw[0x1f]=0x89;
    actor.raw[0x20]=18; actor.raw[0x21]=56;
    require(actor.action_timer()==0x0123 && actor.direction_timer()==0x0456 &&
            actor.door_link()==0x89abcdef && actor.contact_cell()==0x3812,"Actor word and dword layout");
}
}

int main(int argc,char** argv) {
    if (argc!=2) return 2;
    const std::filesystem::path directory=argv[1];
    const auto catalog=ActorCatalog::load(directory/"WOE.EXE");
    // Doubling a wide direction must not wrap into sector zero.
    constexpr auto wide = std::numeric_limits<unsigned>::max() / 2 + 1;
    for (unsigned index : {8u, wide}) {
        try {
            catalog.bearing(index);
            return 3;
        } catch (const std::out_of_range&) {}
        try {
            catalog.detects(index, 0);
            return 4;
        } catch (const std::out_of_range&) {}
    }
    RscArchive archive(directory/"WOE.RSC");
    const auto librarySize=std::filesystem::file_size(directory/"WOE.LIB");
    std::size_t total = 0, usedProfiles = 0;
    for (unsigned number=0;number<LevelData::level_count;++number) {
        const auto level=Level::load(archive,number,librarySize);
        const auto& actors=level.instances().entities;
        const auto& profiles=catalog.profiles(number);
        const auto& ref=dos[number];
        require(actors.size()==ref.placements && fingerprint(actors)==ref.recordsHash,"Actor order and initial bytes");
        require(profiles.size()==ref.profiles && fingerprint(profiles)==ref.profilesHash,"Complete level profiles");
        const auto images=level.sprites();
        woe_test::Digest hash;
        for (const auto& image : images)
            hash.bytes(image);
        require(hash.value == bankHashes[number], "Original indexed sprite bank");
        std::set<unsigned> used;
        unsigned allies=0;
        for (unsigned ordinal=0;ordinal<actors.size();++ordinal) {
            const auto& actor=level.actor(ordinal);
            const auto& profile=catalog.profile(number,actor.base());
            require(&actor==&actors[ordinal] && actor.dispatch()==0 && actor.orientation()<8 &&
                    !actor.action_timer() && !actor.direction_timer() && !actor.door_link() &&
                    !actor.contact_cell(),"Actor identity and initial state");
            if (actor.flags()&0x20)
                require(catalog.contact_argument(profile.contact_class())==3,"Original contact class");
            else {
                const auto selector=actor.attack_selector()&0x3f;
                const auto& shot=catalog.projectile(actor.attack_selector());
                require(shot.projectileType==0xb8+selector && shot.lifetime>0 &&
                        shot.correctsCourse==(selector==5 || selector==6 || selector==20),
                        "Original ranged selector and guidance");
            }
            allies+=actor.allied();
            if (used.insert(profile.sprite_base()).second) check_sequences(actor,images.size());
            const auto idle=actor.current_frames();
            require(idle.first==profile.sprite_base() && idle.first<images.size(),"Initial sprite reference");
        }
        require(allies==ref.allies,"Original affiliations");
        if (number==5) check_actor(level,catalog);
        if (number==9) require(!used.count(0xf7) && catalog.profile(9,0xf7).action_frame()==1,
                              "Unused original profile in 009");
        total+=actors.size();
        usedProfiles+=used.size();
    }
    require(total==2472 && usedProfiles==68,"Complete campaign population");
    check_random(directory/"WOE.RSC");
}
