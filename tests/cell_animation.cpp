#include "geometry/viewport.h"
#include "reference_digest.h"
#include "render/level_assets.h"
#include "render/level_renderer.h"
#include "resources/game_random.h"
#include "resources/instances.h"
#include "resources/rsc_archive.h"
#include "test_check.h"
#include "test_video.h"
#include "world/level.h"
#ifdef WOE_GPU
#include "metal_frames.h"
#include "render/helmet.h"
#endif

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {
using namespace woe;
using woe_test::require;
using Path = std::filesystem::path;

void inventory(const Path& root) {
    constexpr unsigned periodic[]{66,33,119,120,5,61,61,6,13,0,132,0};
    constexpr unsigned randomised[]{6,6,32,1,0,3,0,0,2,0,0,0};
    RscArchive archive(root/"WOE.RSC");
    GameRandom random(root/"WOE.RSC");
    unsigned total = 0;
    for (unsigned n=0; n<LevelData::level_count; ++n) {
        auto level = Level::load(archive,n,std::filesystem::file_size(root/"WOE.LIB"));
        const auto size = level.sprites().size();
        const auto original = level.instances().cells;
        total += unsigned(original.size());
        unsigned loops = 0, draws = 0;
        for (const auto& cell : original) {
            if (cell.random_frame()) ++draws;
            else if (cell.animated()) ++loops;
        }
        require(loops==periodic[n] && draws==randomised[n], "Unexpected cell families");
        const auto* storage = level.instances().cells.data();
        for (unsigned pulse=1; pulse<=40; ++pulse) {
            const auto before = random.position();
            level.accrue_animation_ticks(61);
            require(level.sample_animations({},&random), "Missed cycle");
            require(!level.sample_animations({},&random), "Repeated cycle");
            require(random.position()==(before+draws)%1024, "Unexpected gameplay draws");
            require(storage==level.instances().cells.data(), "Cell list rebuilt");
            for (std::size_t j=0; j<original.size(); ++j) {
                const auto& cell = storage[j];
                const auto& start = original[j];
                require(cell.image()<size && start.base()==cell.base() &&
                        start.x()==cell.x() && start.y()==cell.y(), "Cell placement changed");
                if (!start.animated()) require(start.raw==cell.raw, "Static offset changed");
                else if (start.random_frame()) require(cell.group()<start.frame_count(), "Random frame range");
                else require(cell.group()==(start.group()+pulse)%start.frame_count(), "Cell phase drift");
            }
        }
        level.accrue_animation_ticks(59);
        require(!level.sample_animations({},&random), "Retained interval excess");
    }
    require(total==4500,"Incomplete cell inventory");
    CellSpriteInstance invalid{{0,0,3,9,0,0,0}};
    woe_test::expect_rejection<std::runtime_error>([&]{ invalid.advance_animation(random); }, "Invalid shift");
}

void dos_records(const Path& root) {
    // All seven bytes per placement, sampled at 14B9h after 2D6Bh and D860h.
    // 000 then 002 in one session, preserving the general random cursor.
    constexpr std::uint64_t references[]{
        0x62278bf7db99e12full,0x62278bf7db99e12full,0x61e4689207a2697aull,
        0x79b7b1ce6cce69b9ull,0x9bc6527c2f8ce3bdull,0xeb88ff0d5b2448bdull,
        0x64fb1683e48118abull,0xf6c59777c40bc0cfull,0xa246debd66fea11bull,
        0xf812393b594d9cb6ull,0x10b3089a63408b56ull,0xca5ae0c460c7edffull,
        0x3392280f9be7a136ull,0x47d4e8873b05fc59ull,0x47d4e8873b05fc59ull,
        0xe8982a3d4b5e15d0ull,0xa521aab30809929full,0xeb5311fce7aeccbull,
        0xab43def9fc77bf76ull,0xc1da9806930da0b1ull,0x80fa82a9c84fddedull,
        0x6551ecfaa1e3dd63ull,0xdb78c08505d8441full,0x9448d08824463cf6ull,
        0x36a6faa95867b026ull,0xfdbd0d146a6179d8ull,0xe20e1e89ca57d0fbull,
        0xe7fb0113ffb1816aull,0x10ff695077226facull,0x680555d46c3e9b6cull,
        0x9b82aa4e6dff4196ull,0xf70c9558c068deebull,0x3a4fb51d2284f5beull,
        0xc9c3a911d30103e3ull,0xe6b568aaa079dfc4ull,0xfdcbabd7051e1779ull,
    };
    RscArchive archive(root/"WOE.RSC");
    GameRandom random(root/"WOE.RSC");
    unsigned index = 0;
    for (unsigned n : {0u,2u}) {
        auto level = Level::load(archive,n,std::filesystem::file_size(root/"WOE.LIB"));
        for (unsigned j=0; j<(n ? 23u : 13u); ++j) {
            if (j) {
                level.accrue_animation_ticks(j==1 ? 59 : j==2 ? 1 : 60);
                require(level.sample_animations(level.start_pose(),&random)==(j>=2), "DOS tick boundary");
            }
            require(woe_test::fingerprint(level.instances().cells)==references[index++], "DOS placement snapshot");
        }
    }
    require(random.position()==738,"DOS final cursor");
}

void scanouts(const Path& root, bool metal) {
    // DOSBox-X 155Ah. The two fixed cameras see records 44 and 2.
    constexpr CameraPose tree{0x628200,0x368200,0}, pod{0x668200,0x7c8200,0xc00};
    constexpr std::uint64_t normal[]{0x37bcc3038d1355fdull,0x2995cdfad3ceb8cfull,0x3cd13293a65daf18ull,
                                     0xc860f000c08b5718ull,0x37bcc3038d1355fdull};
    constexpr std::uint64_t inside[]{0x19770c1e0895a938ull,0x45c257022a466343ull,0xab50bf82b15a36d7ull,
                                     0x59b13ec0bf0badbfull,0xa42fbb5c19decef3ull};
    constexpr std::uint64_t infrared[]{0x29caccc733cd4c04ull,0xfc02db903752d75aull,0xb1d9297b1cda87b8ull};
    TestVideo video(metal);
    const auto wide = Viewport::expanded(856,480,2,100,false);
#ifdef WOE_GPU
    std::optional<MetalFrames> gpu;
    if (metal) gpu.emplace(Helmet(root,Viewport(3)));
#endif
    auto assets = LevelAssets::load(root);
    LevelRenderer scene(assets,2);
#ifdef WOE_GPU
    if (gpu) scene.initialize_gpu(gpu->device.get());
#endif
    auto& level = assets.level;
    const auto render = [&](const Viewport& view, CameraPose pose, Shading shading) {
        scene.configure(view);
        const auto pixels = scene.render(pose,shading).pixels;
#ifdef WOE_GPU
        if (gpu) {
            woe_test::require_sdl(gpu->world.resize(view.width(),view.height()));
            scene.render_gpu(gpu->world.colorTarget(),pose,shading);
            gpu->compare(gpu->world.colorTarget(),view.width(),view.height(),pixels);
        }
#endif
        return woe_test::rgb_digest(pixels);
    };
    GameRandom random(root/"WOE.RSC");
    for (int i=0; i<278; ++i) random.next(); // Measured GS:2575E at first scanout.
    const Viewport classic;
    const auto panoramic = Viewport::expanded(560,240,1,120,true);
    std::uint64_t lastWide = 0;
    for (unsigned j=0; j<5; ++j) {
        if (j) {
            level.accrue_animation_ticks(60);
            level.sample_animations(pod,&random); // Tree is outside the visible region.
        }
        const auto before = woe_test::fingerprint(level.instances().cells);
        require(render(classic,tree,Shading::original_static)==normal[j],"DOS tree");
        if (j<3) require(render(classic,tree,Shading::infrared)==infrared[j],"DOS infrared tree");
        require(render(classic,pod,Shading::original_static)==inside[j],"DOS simultaneous cells");
        const auto current = render(wide,pod,Shading::original_static);
        require(current!=lastWide, "Frozen wide sequence");
        lastWide = current;
        render(panoramic,tree,Shading::infrared);
        require(woe_test::fingerprint(level.instances().cells)==before &&
                random.position()==278+6*j, "Rendering advanced the simulation");
    }
}
}

int main(int argc, char** argv) try {
    const bool metal = argc==3 && std::string_view(argv[2])=="--metal";
    if (!metal && argc!=2) return 2;
    if (!metal) {
        inventory(argv[1]);
        dos_records(argv[1]);
    }
    scanouts(argv[1],metal);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
