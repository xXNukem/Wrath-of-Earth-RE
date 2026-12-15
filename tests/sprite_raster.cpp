#include "test_check.h"
#include "reference_digest.h"
#include "render/level_renderer.h"
#include "door_render_cycle.h"
#include "world/actor_decision.h"
#include "resources/game_random.h"
#include "render/sprites/sprite_raster.h"
#include "resources/rsc_archive.h"
#include <vortex/render/first_person/render_workers.h>
#ifdef WOE_GPU
#include "test_video.h"
#include <SDL3/SDL.h>
#include <vortex/gpu/presenter.h>
#endif

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using woe_test::require;

template<class Draw>
void check_missing_texture(Draw draw, int slot) {
    try {
        draw();
    } catch (const std::runtime_error& error) {
        if (error.what() == "Missing referenced texture slot " + std::to_string(slot)) return;
        throw;
    }
    throw std::runtime_error("Renderer accepted an absent referenced texture");
}

void exercise(const woe::ShadeTables& shades, unsigned threads, int scale) {
    const woe::Viewport view(scale);
    vortex::first_person::RenderWorkers workers(threads);
    constexpr std::uint32_t background = 0xffabcdef;
    woe::WallFrame frame;
    frame.hits.resize(view.width());
    frame.pixels.assign(view.width() * view.height(), background);
    vortex::sprites::Bank bank;
    for (const int index : {0x20, 0x30, 0x40}) {
        vortex::sprites::Image image;
        image.texture.width = image.texture.height = 64;
        image.indices.assign(4096, index);
        bank.images.push_back(std::move(image));
    }
    std::array<std::uint32_t,256> colors;
    for (unsigned i = 0; i < colors.size(); ++i) colors[i] = 0xff000000 + i;
    const woe::WorldSprite near{65536,0,1,0,16,{},false,{}};
    auto far = near;
    far.base = 0;
    far.x *= 4;
    far.light = 17;
    auto tied = near;
    tied.base = 2;
    std::vector<woe::WorldSprite> objects{near, far, tied};
    auto draw = [&] {
        woe::draw_sprites({bank,objects}, {0,0,0}, {0,65536,0}, shades, colors,
                          workers, view, woe::Shading::original_static, frame);
    };
    auto pixel = [&](int x, int y, int sub = 0) {
        return frame.pixels[y * scale * view.width() + x * scale + sub];
    };
    // Two holes expose the far layer on the left. One exposes the earlier tie on the right.
    for (int u : {31,32}) bank.images[2].indices[32*64+u] = 0;
    bank.images[1].indices[32*64+31] = 0;
    for (int x : {126,127}) {
        auto& wall = frame.hits[x*scale];
        wall.kind = 1;
        wall.depth = near.x - (x == 126);
    }
    draw();
    require(pixel(128,81) == colors[0x40], "Last equal-depth opaque sprite wins");
    require(pixel(128,82) == colors[0x21], "Far shaded sprite visible through both holes");
    require(pixel(129,82) == colors[0x30], "Transparent tie preserves earlier sprite");
    require(pixel(126,81) == background && pixel(127,81) == background, "Nearer and equal walls win");
    if (scale > 1) require(pixel(127,81,1) == colors[0x40], "Independent physical wall depth");
    objects = {far};
    auto& indices = bank.images[0].indices;
    for (int v = 0; v < 64; ++v)
        std::fill_n(indices.begin()+64*v, 64, 1+v);
    objects[0].light = 16;
    std::fill(frame.pixels.begin(),frame.pixels.end(),background);
    draw();
    if (scale == 1) require(pixel(128,58) == background && pixel(128,59) == colors[shades.translate(0,2)] &&
          pixel(128,81) == colors[shades.translate(0,31)] && pixel(128,82) == colors[shades.translate(0,34)] &&
          pixel(128,104) == colors[shades.translate(0,63)] && pixel(128,105) == background, "Reduced vertical phase and edges");
    objects[0].alternate = true;
    std::fill(frame.pixels.begin(),frame.pixels.end(),background);
    draw();
    require(pixel(128,81) == colors[255] && pixel(128,82) == background &&
          pixel(129,82) == colors[255], "Alternate logical parity");
}

template<class Draw>
void compare_actor_animation(woe::LevelAssets& assets,woe::LevelRenderer& scene,
                             const std::filesystem::path& directory,Draw draw) {
    // Keep a fixed view of Rad-out 17 while his own simulation changes sequence.
    const woe::CameraPose radView{0x648000,0x0b8000,0x800};
    woe::GameRandom general(directory/"WOE.RSC"), heading(directory/"WOE.RSC",woe::RandomTable::actorHeading);
    woe::ActorStep step{radView,4,1,false,assets.actors,general,heading};
    const auto& rad=assets.level.actor(17);
    assets.level.update_actor(17,step);
    const auto bank=assets.level.sprites();
    vortex::sprites::Bank measured;
    measured.images.resize(1);
    auto& image=measured.images.front();
    image.texture.width=image.texture.height=64;
    const std::vector<woe::WorldSprite> none;
    const woe::SpriteBatch empty{measured,none};
    const auto background=scene.render(radView,woe::Shading::original_static,&empty).pixels;
    auto sample=[&](unsigned state,unsigned phase) {
        require(rad.dispatch()==state && rad.group()==phase,"Unexpected Rad-out sequence");
        const auto record=rad.raw;
        auto pixels=draw(radView);
        // N_NORM:2ECBh in DOSBox-X, heading 800h and actor orientation 6.
        constexpr unsigned walking[]{246,254,262,270};
        const auto& original=bank.at(state==2 ? walking[phase] : 272+phase);
        image.indices.assign(original.begin(),original.end());
        const std::vector<woe::WorldSprite> onlyRad{{rad.x(),rad.y(),0,0,
            assets.level.attribute(rad.cell_x(),rad.cell_y(),0),{},false,{}}};
        const woe::SpriteBatch isolated{measured,onlyRad};
        const auto expected=scene.render(radView,woe::Shading::original_static,&isolated).pixels;
        require(pixels.size() == expected.size() && background.size() == expected.size(),
                "Actor isolation frame dimensions");
        unsigned opaque=0;
        for (std::size_t i=0;i<expected.size();++i) if (expected[i]!=background[i]) {
            ++opaque;
            require(pixels[i]==expected[i],"Visible Rad-out differs from the DOS-selected image");
        }
        require(opaque>0,"Rad-out must be visible");
        require(rad.raw==record,"Presentation changed the live actor");
    };
    sample(2,0);
    auto advance=[&](unsigned ticks,unsigned state,unsigned phase) {
        assets.level.accrue_animation_ticks(ticks);
        assets.level.sample_animations(radView);
        assets.level.update_actor(17,step);
        sample(state,phase);
    };
    for (unsigned phase=1;phase<4;++phase) advance(60,2,phase);
    step.player.x=rad.x();
    step.player.y=rad.y();
    assets.level.update_actor(17,step);
    sample(3,0);
    advance(30,3,1);
    advance(30,3,2);
}

#ifdef WOE_GPU
void compare_gpu(const std::filesystem::path& directory, int scale) {
    using woe_test::require_sdl;
    const auto view=scale ? woe::Viewport(scale) : woe::Viewport::expanded(3444,1440,6,100,false);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Sprite comparison",view.width(),view.height(),SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    require_sdl(bool(window));
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> presenter(
        vortex::gpu::createPresenter(window.get(),SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV),SDL_DestroyRenderer);
    require_sdl(bool(presenter));
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture(SDL_CreateTexture(presenter.get(),
        SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,view.width(),view.height()),SDL_DestroyTexture);
    require_sdl(bool(texture));
    auto* target=static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(SDL_GetTextureProperties(texture.get()),
        SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
    require_sdl(target);
    auto assets = woe::LevelAssets::load(directory);
    woe::LevelRenderer scene(assets,2,scale ? scale : 1);
    scene.configure(view);
    scene.initialize_gpu(vortex::gpu::presenterDevice(presenter.get()));
    auto pose=woe::initial_camera_pose(assets.level);
    pose.heading=0;
    vortex::sprites::Bank bank;
    bank.images.resize(2);
    for (unsigned n=0;n<bank.images.size();++n) {
        auto& image=bank.images[n];
        image.texture.width=image.texture.height=64;
        for (int i=0;i<4096;++i)
            image.indices.push_back((i/64+i%64+n)%3 ? 1+(i/64+2*i%64+n)%127 : 0);
    }
    const woe::WorldSprite near{int(pose.x)+32768,int(pose.y),0,0,16,{},false,{}};
    auto far=near;
    far.x+=3*65536;
    far.light=17;
    auto tied=near;
    tied.base=1;
    tied.alternate=true;
    std::vector<woe::WorldSprite> objects{near,far,tied};
    const woe::SpriteBatch batch{bank,objects};
    auto compare = [&](woe::CameraPose camera, woe::Shading shading, const woe::SpriteBatch* override) {
        const auto expected = scene.render(camera, shading, override).pixels;
        if (override)
            require(expected != scene.render(camera, shading).pixels, "Synthetic sprites must be visible");
        scene.render_gpu(target, camera, shading, override);
        require_sdl(SDL_SetRenderTarget(presenter.get(),texture.get()));
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> raw(
            SDL_RenderReadPixels(presenter.get(),nullptr),SDL_DestroySurface);
        require_sdl(bool(raw));
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixels(
            SDL_ConvertSurface(raw.get(),SDL_PIXELFORMAT_RGBA8888),SDL_DestroySurface);
        require_sdl(bool(pixels));
        require(pixels->w == view.width() && pixels->h == view.height() &&
              expected.size() == woe_test::frame_pixel_count(view.width(), view.height()),
              "CPU/GPU frame dimensions");
        for (int y=0;y<view.height();++y) {
            const auto* row=reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(pixels->pixels)+y*pixels->pitch);
            require(std::equal(row,row+view.width(),expected.begin()+y*view.width()),"CPU/GPU RGBA mismatch");
        }
        require_sdl(SDL_SetRenderTarget(presenter.get(),nullptr));
        return expected;
    };
    for (auto shading : {woe::Shading::original_static, woe::Shading::unshaded})
        compare(pose, shading, &batch);

    if (!scale) {
        for (int angle : {0,319,1024,2391,4095}) {
            pose.heading=std::uint16_t(angle);
            compare(pose,woe::Shading::original_static,nullptr);
        }
        return;
    }
    // Reuse the same resident scene through both full opening and closing cycles.
    auto compare_phase = [&](woe::CameraPose camera, int) {
        for (auto shading : {woe::Shading::original_static, woe::Shading::unshaded})
            compare(camera, shading, nullptr);
    };
    door_test::cycle(assets, scene, door_test::vertical, 50, compare_phase);
    door_test::cycle(assets, scene, door_test::lateral, 78, compare_phase);
    // Keep the resident textures through A3 changes and linked field-panel slot writes.
    const woe::CameraPose fieldControl{0x548000,0x248000,0x800};
    const woe::CameraPose fieldPanel{0x4a8000,0x268000,0xc00};
    const auto activeField = scene.render(fieldPanel).pixels;
    scene.render_gpu(target, fieldControl);
    const auto selected = scene.use_targets();
    require(selected.wall && selected.wall->x == 83 && selected.wall->y == 36 && selected.wall->face == 3,
          "Metal center wall target");
    assets.level.update_interaction(4, true, selected);
    require(assets.level.attribute(83,36,3) == 0x54, "Metal field switch");
    compare(fieldControl, woe::Shading::original_static, nullptr);
    require(scene.render(fieldPanel).pixels != activeField, "Linked field texture stayed visible");
    compare(fieldPanel, woe::Shading::original_static, nullptr);
    for (int i = 0; i < 64; ++i) assets.level.update_interaction(4,false,{});
    require(assets.level.update_interaction(4,true,selected), "Repeated field use was not handled");
    require(assets.level.attribute(83,36,3) == 0x3a, "Reactivated wall appearance");
    compare(fieldControl, woe::Shading::original_static, nullptr);
    compare(fieldPanel, woe::Shading::original_static, nullptr);
    compare_actor_animation(assets,scene,directory,[&](woe::CameraPose camera) {
        return compare(camera,woe::Shading::original_static,nullptr);
    });
    if (scale == 1) {
        auto sparse = woe::LevelAssets::load(directory);
        const int slot = scene.render(pose).hits.at(view.width() / 2).slot;
        sparse.textures.at(slot).reset();
        woe::LevelRenderer incomplete(sparse, 2, scale);
        incomplete.initialize_gpu(vortex::gpu::presenterDevice(presenter.get()));
        check_missing_texture([&] { incomplete.render(pose); }, slot);
        check_missing_texture([&] { incomplete.render_gpu(target, pose); }, slot);
    }
}
#endif
}

int main(int argc, char** argv) try {
#ifdef WOE_GPU
    if (argc==3 && (std::string(argv[2])=="--metal" || std::string(argv[2])=="--gpu")) {
        TestVideo video(true);
        for (int scale = 0; scale <= 5; ++scale) compare_gpu(std::filesystem::path(argv[1]).parent_path(),scale);
        return 0;
    }
#endif
    if (argc != 2) throw std::runtime_error("Expected shading archive");
    woe::RscArchive archive(argv[1]);
    woe::ShadeTables shades(archive);
    exercise(shades, 1, 1);
    exercise(shades, 4, 1);
    for (int scale = 2; scale <= 5; ++scale) exercise(shades, 4, scale);
    if (std::filesystem::exists(std::filesystem::path(argv[1]).parent_path() / "WOE.LIB") &&
        std::filesystem::exists(std::filesystem::path(argv[1]).parent_path() / "WOE.EXE")) {
        const auto directory=std::filesystem::path(argv[1]).parent_path();
        auto assets = woe::LevelAssets::load(directory);
        woe::LevelRenderer renderer(assets, 2);
        // Original VGA frames with only the requested node families dispatched.
        auto check_dos_frame = [&](std::optional<woe::CameraPose> pose, std::uint64_t reference) {
            const auto frame = renderer.render(pose, woe::Shading::original_static, nullptr,
                                               woe::LevelObjects::sprites_only);
            require(woe_test::rgb_digest(frame.pixels) == reference, "DOS level sprite frame");
        };
        check_dos_frame(std::nullopt, 0xe2348156ba3cbd24ull);
        check_dos_frame(woe::CameraPose{0x4f8000,0x038000,1024}, 0x746dcb581e7f4328ull);
        auto pose = woe::initial_camera_pose(assets.level);
        pose.heading = 0;

        vortex::sprites::Bank bank;
        bank.images.resize(1);
        auto& image = bank.images.front();
        image.texture.width = image.texture.height = 64;
        image.indices.assign(4096, 0x20);
        std::vector<woe::WorldSprite> objects{{int(pose.x)+32768,int(pose.y),0,0,16,{},false,{}}};
        const woe::SpriteBatch batch{bank,objects};
        const std::vector<woe::WorldSprite> empty;
        const woe::SpriteBatch empty_batch{bank, empty};
        const auto before = renderer.render(pose, woe::Shading::original_static, &empty_batch);
        auto after = renderer.render(pose, woe::Shading::original_static, &batch);
        require(after.pixels != before.pixels, "LevelRenderer post-wall pass");
        image.indices.assign(4096, 0);
        after = renderer.render(pose, woe::Shading::original_static, &batch);
        require(after.pixels == before.pixels, "Transparent sprite preserves the world frame");
        compare_actor_animation(assets,renderer,directory,[&](woe::CameraPose camera) {
            return renderer.render(camera).pixels;
        });
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
