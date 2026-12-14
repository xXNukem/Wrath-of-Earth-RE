#include "level_fixture.h"
#include "reference_digest.h"
#include "test_check.h"
#include "test_video.h"
#include "geometry/viewport.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "resources/combat_lighting.h"
#include "resources/game_random.h"
#include "resources/level_stream.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#endif

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace woe;
using woe_test::require;
using Pixels = std::vector<std::uint32_t>;
constexpr auto normal = Shading::original_static;
constexpr auto infrared = Shading::infrared;

// FNV-1a of the 256x164 VGA indices captured at 0866:155A, before the HUD.
// A private capture directory additionally enables a byte-for-byte comparison.
void compare(const Pixels& pixels, const std::filesystem::path& captures,
             const std::string& tag, std::uint64_t digest) {
    if (!captures.empty()) {
        std::ifstream input(captures / (tag + ".idx"), std::ios::binary);
        if (!input) throw std::runtime_error("Missing DOS capture " + tag);
        unsigned differences = 0;
        for (auto pixel : pixels) differences += input.get() != int(pixel >> 24);
        if (differences || input.get() != std::char_traits<char>::eof())
            throw std::runtime_error(tag + " DOS differences " + std::to_string(differences));
    }
    if (woe_test::index_digest(pixels) != digest) throw std::runtime_error(tag + " DOS digest mismatch");
}

template<class Draw>
void compare_start(const LevelAssets& assets, const std::filesystem::path& captures, const Draw& draw,
                   CameraPose start, const Pixels& base, const Pixels& thermal, const Pixels& restored) {
    constexpr auto normalHash = 0xb564b7318b394c95ULL;
    constexpr auto infraredHash = 0x3abe6c1f97bbac51ULL;
    compare(base,captures,"normal",normalHash);
    compare(thermal,captures,"infra",infraredHash);
    compare(restored,captures,"back",normalHash);
    require((thermal.front() >> 24) == 0xc0 && (thermal[163*256] >> 24) == 0x5b,
            "Ceiling key or paired floor translation");
    const auto replay = [&](Shading mode, const std::string& tag) {
        compare(draw(start,mode),captures,tag,mode == normal ? normalHash : infraredHash);
        woe_test::Digest hash;
        std::ifstream input;
        if (!captures.empty()) input.open(captures / (tag + ".dac"),std::ios::binary);
        for (const auto& rgb : assets.palette.dac) {
            hash.bytes(rgb);
            if (!captures.empty()) {
                for (auto channel : rgb) require(input.get() == channel, "DOS DAC channel mismatch");
            }
        }
        require(hash.value == 0x33adbe79f442fb19ULL, "DOS live DAC digest");
    };
    replay(normal,"n0");
    replay(infrared,"i0");
    replay(normal,"n1");
}

template<class Draw>
void check_surfaces(const LevelAssets& assets, LevelRenderer& scene, const Draw& draw, int scale) {
    // Native controls from primary_walls, secondary_faces and sprite_raster.
    // These have no isolated infrared VGA reference.
    constexpr CameraPose corner{0x398000,0x6d8000,512};
    constexpr CameraPose band{0x4f8000,0x038000,1024};
    draw(corner,infrared);
    const auto upper = draw(band,infrared);
    draw({0x4a8000,0x268000,0xc00},infrared);
    draw({0x128000,0x378000,0x400},infrared);
    if (scale == 1) {
        const auto inset = scene.render(corner,infrared).hits.at(128);
        require(inset.kind == 2 && inset.light == assets.level.attribute(inset.x,inset.y,5) >> 4,
                "Inset infrared selector");
        // Near band at (79,5), approaching from (79,4). The first texel
        // is row 15 of column 32, quadrant 1 of slot 228.
        const auto texel = assets.textures.at(228).value().indices[1024+32*16+15];
        const auto t = assets.level.attribute(79,4,5) >> 4;
        require((upper[22*256+128] >> 24) == assets.shade_tables.translate(16+t,texel),
                "Secondary face infrared sample");
    }
}

template<class Draw>
void check_mentor(LevelAssets& assets, const std::filesystem::path& captures, const Draw& draw,
                  int scale, bool metal) {
    // IM-016B gives the decoded level-000 Mentor offset. Retain the original
    // remaining streams while varying only actor fields and one cell.
    auto bytes = assets.level.decoded();
    const auto& original = assets.level.resource();
    std::size_t end = 0;
    decode_level_stream(original,16*1024*1024,end);
    const level_fixture::Bytes tail(original.begin()+end,original.end());
    const auto load = [&](std::uint8_t flags, std::uint8_t selector, std::uint8_t a5) {
        bytes.at(0x2a401+0x10) = flags;
        bytes.at(0x2a401+0x0c) = selector;
        bytes.at(0x10080+13*256+88) = a5;
        assets.level = level_fixture::load_fixture(bytes,~std::uint64_t{},tail,
                                                   metal ? "ir-metal.rsc" : "ir-cpu.rsc");
    };
    constexpr CameraPose mentor{0x588200,0xb8200,0x400};
    constexpr CameraPose occluded{0x568200,0xd8200,0};
    const auto actor = [&](const std::string& tag, std::uint64_t normalHash, std::uint64_t infraredHash) {
        auto visible = draw(mentor,normal);
        auto hot = draw(mentor,infrared);
        if (scale == 1) {
            compare(visible,captures,"m4-"+tag,normalHash);
            compare(hot,captures,"m6-"+tag,infraredHash);
            compare(draw(occluded,normal),captures,"a4-"+tag,0x10713d5a5d4d08ccULL);
            compare(draw(occluded,infrared),captures,"a6-"+tag,0xb2c1a89e081cbc2bULL);
        }
        return std::pair{std::move(visible),std::move(hot)};
    };
    constexpr auto hiddenHash = 0x7b3f7c1163ca1ba1ULL;
    constexpr auto hotHash = 0xd52b9e284a4a4cb3ULL;
    constexpr auto changedHash = 0x3f9d2f4954c69575ULL;
    const auto [visible,hot] = actor("77-6",0xcd4d957e0eb446aaULL,hotHash);
    load(0x4f,6,0x80);
    const auto [hidden,same] = actor("79-6",hiddenHash,hotHash);
    require(visible != hidden && same == hot, "Type 4 visibility veto");
    load(0x4f,11,0x80);
    const auto [stillHidden,changed] = actor("79-11",hiddenHash,changedHash);
    require(changed != hot && stillHidden == hidden, "Actor +0Ch selector");
    if (scale != 1) return;
    load(0x4f,11,0x8f);
    compare(draw(mentor,infrared),captures,"t143",changedHash);
    load(0x4f,11,0x2f);
    compare(draw(mentor,infrared),captures,"t47",0xe65668abb6b1b056ULL);
    bytes.at(0x2a401+0x13) = 0x80;
    load(0x4f,11,0x80);
    require(draw(mentor,infrared) != changed, "Alternate columns were ignored");
}

void verify(const std::filesystem::path& dir, const std::filesystem::path& captures, int scale, bool metal) {
    auto assets = LevelAssets::load(dir);
    CombatLighting lighting(dir);
    GameRandom random(dir/"WOE.RSC");
    lighting.advance(4,random);
    assets.apply_palette(lighting,{});
    const auto palette = assets.palette.dac;
    const auto tables = assets.shade_tables.lighting(true);
    for (unsigned t = 0; t < 16; ++t) {
        const auto row = assets.shade_tables.translation(16+t);
        require(tables.resolve(t,0).translation == row && tables.resolve(t,127).translation == row,
                "Infrared translation changed with depth");
    }
    if (scale == 1) {
        for (unsigned i = 0; i < 256; ++i) assets.planes.colors[i] = i * 0x01010100u + 255;
    }
#ifdef WOE_GPU
    const Viewport view(scale);
    std::optional<MetalFrames> gpu;
    if (metal) {
        gpu.emplace(Helmet(dir,view));
        woe_test::require_sdl(gpu->world.resize(view.width(),view.height()));
    }
#endif
    LevelRenderer scene(assets,4,scale);
    LevelRenderer serial(assets,1,scale);
#ifdef WOE_GPU
    if (gpu) scene.initialize_gpu(gpu->device.get());
#endif
    const auto draw = [&](CameraPose pose, Shading shading) {
        auto pixels = scene.render(pose,shading).pixels;
        require(serial.render(pose,shading).pixels == pixels, "Infrared worker mismatch");
#ifdef WOE_GPU
        if (gpu) {
            scene.render_gpu(gpu->world.colorTarget(),pose,shading);
            gpu->compare(gpu->world.colorTarget(),view.width(),view.height(),pixels);
        }
#endif
        return pixels;
    };
    constexpr CameraPose start{0x218200,0x7b8200,0xee8};
    const auto base = draw(start,normal);
#ifdef WOE_GPU
    if (gpu && scale == 1) {
        bool rejected = false;
        try {
            scene.render_gpu(nullptr,start,infrared);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "Invalid Metal target accepted");
    }
#endif
    const auto thermal = draw(start,infrared);
    const auto restored = draw(start,normal);
    require(base != thermal && restored == base, "View switch failed to restore normal frame");
    require(assets.palette.dac == palette, "Infrared changed the DAC");
    if (scale == 1) compare_start(assets,captures,draw,start,base,thermal,restored);
    check_surfaces(assets,scene,draw,scale);
    check_mentor(assets,captures,draw,scale,metal);
}
}

int main(int argc,char** argv) {
    if (argc != 3 && argc != 4) return 2;
    return woe_test::verify_hud_scales(argv[2],[&](int scale,bool metal) {
        verify(argv[1],argc == 4 ? argv[3] : "",scale,metal);
    });
}
