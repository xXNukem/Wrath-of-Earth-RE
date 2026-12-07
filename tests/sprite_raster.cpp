#include "game/sprite_raster.h"
#include "resources/rsc_archive.h"
#include <vortex/render/first_person/render_workers.h>
#ifdef WOE_GPU
#include <SDL3/SDL.h>
#include <vortex/gpu/presenter.h>
#endif
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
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
    check(pixel(128,81) == colors[0x40], "Last equal-depth opaque sprite wins");
    check(pixel(128,82) == colors[0x21], "Far shaded sprite visible through both holes");
    check(pixel(129,82) == colors[0x30], "Transparent tie preserves earlier sprite");
    check(pixel(126,81) == background && pixel(127,81) == background, "Nearer and equal walls win");
    if (scale > 1) check(pixel(127,81,1) == colors[0x40], "Independent physical wall depth");
    objects = {far};
    auto& indices = bank.images[0].indices;
    for (int v = 0; v < 64; ++v)
        std::fill_n(indices.begin()+64*v, 64, 1+v);
    objects[0].light = 16;
    std::fill(frame.pixels.begin(),frame.pixels.end(),background);
    draw();
    check(pixel(128,58) == background && pixel(128,59) == colors[shades.translate(0,2)] &&
          pixel(128,81) == colors[shades.translate(0,31)] && pixel(128,82) == colors[shades.translate(0,34)] &&
          pixel(128,104) == colors[shades.translate(0,63)] && pixel(128,105) == background, "Reduced vertical phase and edges");
    objects[0].alternate = true;
    std::fill(frame.pixels.begin(),frame.pixels.end(),background);
    draw();
    check(pixel(128,81) == colors[255] && pixel(128,82) == background &&
          pixel(129,82) == colors[255], "Alternate logical parity");
}

#ifdef WOE_GPU
void compare_metal(const std::filesystem::path& directory, int scale) {
    check(SDL_Init(SDL_INIT_VIDEO), SDL_GetError());
    const woe::Viewport view(scale);
    std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Sprite comparison",view.width(),view.height(),SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    check(bool(window),SDL_GetError());
    std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> presenter(
        vortex::gpu::createPresenter(window.get(),SDL_GPU_SHADERFORMAT_MSL),SDL_DestroyRenderer);
    check(bool(presenter),SDL_GetError());
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> texture(SDL_CreateTexture(presenter.get(),
        SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,view.width(),view.height()),SDL_DestroyTexture);
    check(bool(texture),SDL_GetError());
    auto* target=static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(SDL_GetTextureProperties(texture.get()),
        SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
    check(target,SDL_GetError());
    woe::LevelRenderer scene(directory,2,scale);
    scene.initialize_gpu(vortex::gpu::presenterDevice(presenter.get()));
    auto pose=woe::initial_camera_pose(scene.level());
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
    for (auto shading : {woe::Shading::original_static,woe::Shading::unshaded}) {
        auto expected=scene.render(pose,shading,&batch).pixels;
        check(expected!=scene.render(pose,shading).pixels,"Synthetic sprites must be visible");
        scene.render_gpu(target,pose,shading,&batch);
        check(SDL_SetRenderTarget(presenter.get(),texture.get()),SDL_GetError());
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> raw(
            SDL_RenderReadPixels(presenter.get(),nullptr),SDL_DestroySurface);
        check(bool(raw),SDL_GetError());
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> pixels(
            SDL_ConvertSurface(raw.get(),SDL_PIXELFORMAT_RGBA8888),SDL_DestroySurface);
        check(bool(pixels),SDL_GetError());
        for (int y=0;y<view.height();++y) {
            const auto* row=reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(pixels->pixels)+y*pixels->pitch);
            check(std::equal(row,row+view.width(),expected.begin()+y*view.width()),"CPU/Metal RGBA mismatch");
        }
        check(SDL_SetRenderTarget(presenter.get(),nullptr),SDL_GetError());
    }
}
#endif
}

int main(int argc, char** argv) try {
#ifdef WOE_GPU
    if (argc==3 && std::string(argv[2])=="--metal") {
        for (int scale : {1,2}) compare_metal(std::filesystem::path(argv[1]).parent_path(),scale);
        SDL_Quit();
        return 0;
    }
#endif
    if (argc != 2) throw std::runtime_error("Expected shading archive");
    woe::RscArchive archive(argv[1]);
    woe::ShadeTables shades(archive);
    exercise(shades, 1, 1);
    exercise(shades, 4, 1);
    exercise(shades, 4, 2);
    if (std::filesystem::exists(std::filesystem::path(argv[1]).parent_path() / "WOE.LIB") &&
        std::filesystem::exists(std::filesystem::path(argv[1]).parent_path() / "WOE.EXE")) {
        woe::LevelRenderer renderer(std::filesystem::path(argv[1]).parent_path(), 2);
        auto pose = woe::initial_camera_pose(renderer.level());
        pose.heading = 0;
        const auto before = renderer.render(pose);
        vortex::sprites::Bank bank;
        bank.images.resize(1);
        auto& image = bank.images.front();
        image.texture.width = image.texture.height = 64;
        image.indices.assign(4096, 0x20);
        std::vector<woe::WorldSprite> objects{{int(pose.x)+32768,int(pose.y),0,0,16,{},false,{}}};
        const woe::SpriteBatch batch{bank,objects};
        auto after = renderer.render(pose, woe::Shading::original_static, &batch);
        check(after.pixels != before.pixels, "LevelRenderer post-wall pass");
        image.indices.assign(4096, 0);
        after = renderer.render(pose, woe::Shading::original_static, &batch);
        check(after.pixels == before.pixels, "Transparent sprite preserves the world frame");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
