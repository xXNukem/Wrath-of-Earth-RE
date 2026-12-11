#include <vortex/platform/sdl_presentation.h>
#include "geometry/viewport.h"
#include "app/play_level.h"
#include "app/campaign_replay.h"
#include "app/test_poses.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#ifdef WOE_GPU
#include <vortex/gpu/presenter.h>
#endif

#include <memory>
#include <string_view>

namespace {
int fail(const char* operation)
{
    SDL_Log("%s failed: %s", operation, SDL_GetError());
    return 1;
}

int run(int scale,bool gpu,bool world_only, woe::HudMode mode, woe::Shading shading, bool single_frame, unsigned briefingPage, unsigned threads, const char* capture, unsigned startLevel, std::vector<woe::CameraPose> poses, woe::CampaignReplay replay)
{
    using namespace woe;
    const Viewport view(scale);
    std::optional<Helmet> helmet;
    if (!world_only) helmet.emplace("original",view);
    const int width=helmet ? helmet->width() : view.width();
    const int height=helmet ? helmet->height() : view.height();
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window(
        SDL_CreateWindow("Wrath of Earth RE", helmet ? 640 : scene_width * 3, helmet ? 480 : scene_height * 3,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow);
    if (!window) return fail("SDL_CreateWindow");
    SDL_Renderer* presentation=nullptr;
#ifdef WOE_GPU
    if (gpu)
        presentation=vortex::gpu::createPresenter(window.get(),SDL_GPU_SHADERFORMAT_MSL |
                    SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL);
    else
#endif
        presentation=SDL_CreateRenderer(window.get(),nullptr);
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        presentation, SDL_DestroyRenderer);
    if (!renderer) return fail("SDL_CreateRenderer");
    if (!SDL_SetRenderLogicalPresentation(renderer.get(), width, height,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX))
        return fail("SDL_SetRenderLogicalPresentation");

    auto texture=vortex::presentation::createFrameTexture(renderer.get(),width,height,
        gpu ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGBA8888,
        gpu ? SDL_TEXTUREACCESS_TARGET : SDL_TEXTUREACCESS_STATIC, SDL_SCALEMODE_NEAREST,std::nullopt);
    if (!texture) return fail("SDL_CreateTexture");

#ifdef WOE_GPU
    vortex::presentation::FrameTexture worldTexture;
    std::unique_ptr<vortex::gpu::OverlayPass> overlay;
    SDL_GPUTexture* target=nullptr;
    SDL_GPUTexture* worldTarget=nullptr;
    if (gpu) {
        target=static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(SDL_GetTextureProperties(texture.get()),
                                            SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
        if (!target) return fail("GPU color target");
        worldTarget=target;
        if (helmet) {
            worldTexture=vortex::presentation::createFrameTexture(renderer.get(),view.width(),view.height(),
                SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,SDL_SCALEMODE_NEAREST,SDL_BLENDMODE_NONE);
            if (!worldTexture) return fail("GPU world texture");
            worldTarget=static_cast<SDL_GPUTexture*>(SDL_GetPointerProperty(SDL_GetTextureProperties(worldTexture.get()),
                                                     SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER,nullptr));
            if (!worldTarget) return fail("GPU world target");
            overlay=std::make_unique<vortex::gpu::OverlayPass>(vortex::gpu::presenterDevice(renderer.get()));
        }
    }
#endif
    using vortex::input::SDLInput;
    SDLInput input(window.get(),{SDL_SCANCODE_W,SDL_SCANCODE_A,SDL_SCANCODE_S,SDL_SCANCODE_D,
                   SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LALT,SDL_SCANCODE_RALT,
                   SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_LSHIFT,SDL_SCANCODE_RSHIFT,
                   SDL_SCANCODE_ESCAPE,SDL_SCANCODE_SPACE},0);
    PlaySession session("original");
    PlayLevel level("original",startLevel,poses.empty() ? std::optional<CameraPose>{} : poses.front(),threads,scale,session,
                    helmet ? helmet->shared_bank() : nullptr);
#ifdef WOE_GPU
    if (gpu) level.scene.initialize_gpu(vortex::gpu::presenterDevice(renderer.get()));
#endif
    if (helmet && (!single_frame || briefingPage)) {
        level.hud.emplace(helmet->resources(),session.random,session.player,level.simulation.sonar,level.assets.archive());
        level.hud->select(mode);
        level.simulation.attach_hud(*level.hud);
    }
    prepare_replay(replay,session,level.simulation,level.assets.level,SDL_GetTicksNS());
    std::size_t waypoint=0;
    if (briefingPage) {
        auto& hud=*level.hud;
        // Sample the real initialization program at its first portrait update on each page.
        unsigned waits=0;
        for (unsigned tick=0;tick<8192 && waits<briefingPage;++tick) {
            const bool hadPortrait=hud.page.portrait.has_value();
            hud.advance(1);
            if (!hadPortrait && hud.page.portrait) ++waits;
        }
        if (briefingPage==2) hud.advance(25);
        if (waits!=briefingPage) throw std::runtime_error("Missing requested briefing page");
    }
    HudReadouts still;
    still.player=&session.player;
    still.weapons=&session.weapons;
    still.sonar=&level.simulation.sonar;
    still.mode=mode;
    still.cursor=HudPoint{160,120};
    bool drewUseHand=false;
    const auto prepareHud=[&](CameraPose pose) {
        drewUseHand=false;
        if (level.hud) {
            helmet->present(level.hud->page,&level.hud->campaign);
            if (level.hud->page.screen>=0 || level.hud->campaign.active() || level.simulation.game_result()) return;
        }
        if (level.hud) level.simulation.update_sight(level.scene.sight_candidates());
        if (level.hud) level.simulation.prepare_item_readouts(level.scene.use_targets());
        auto& hud=level.hud?level.hud->state:still;
        hud.contact=level.scene.hud_contact();
        hud.shades=&level.assets.shade_tables;
        hud.rightHandMoves=level.simulation.movement().right_hand_moves();
        hud.sceneRowOffset=level.simulation.scene_row_offset();
        // A still capture samples the settled instruments at the unchanged pose.
        if (single_frame) {
            for (unsigned tick=0;tick<128;tick+=4)
                helmet->update(level.assets.level,pose,level.assets.camera.direction(pose.heading),
                               0,tick,hud);
        }
        drewUseHand=helmet->update(level.assets.level,pose,level.assets.camera.direction(pose.heading),
                       level.simulation.stride_phase(),single_frame?128:level.simulation.elapsed_ticks(),hud);
    };
    bool active=false;
    if (!single_frame) SDL_SetRenderVSync(renderer.get(),1);
    while (true) {
        if (!single_frame) {
            auto& simulation = level.simulation;
            simulation.set_use_targets(level.scene.use_targets());
            float scaleX=1,scaleY=1,left,top,right,bottom;
            if (helmet && SDL_RenderCoordinatesFromWindow(renderer.get(),0,0,&left,&top) &&
                SDL_RenderCoordinatesFromWindow(renderer.get(),1,1,&right,&bottom)) {
                scaleX=(right-left)*320/width;
                scaleY=(bottom-top)*240/height;
            }
            const auto result = update_play_input(input,simulation,active,poses.size()>1,scaleX,scaleY);
            if (result == InputResult::quit) return 0;
            if (result == InputResult::capture_failed) return fail("Mouse capture");
            if (simulation.ready_to_load()) {
                poses.clear();
                level.change_level(*level.assets.level.requested_level(),helmet ? &*helmet : nullptr);
            } else if (result == InputResult::next_pose) {
                waypoint = (waypoint + 1) % poses.size();
                simulation.relocate(poses[waypoint], SDL_GetTicksNS());
            }
        }
        bool paletteChanged=level.assets.apply_palette(*session.lighting,session.player.display_flash());
        if (level.hud && helmet->set_contrast(level.hud->state,level.assets.palette,level.assets.planes.colors))
            paletteChanged=true;
        const auto pose = level.simulation.pose();
        const bool redrawWorld=!level.worldPrepared || paletteChanged || (!level.simulation.modal() && !level.simulation.game_result());
#ifdef WOE_GPU
        if (gpu) {
            if (!SDL_FlushRenderer(renderer.get())) return fail("GPU synchronization");
            if (redrawWorld) level.scene.render_gpu(worldTarget,pose,shading,nullptr,level.simulation.item_animation_ticks());
            if (helmet) prepareHud(pose);
            if (helmet && !helmet->compose(*overlay,worldTarget,target)) return fail("GPU helmet");
            if (capture) {
                if (!SDL_SetRenderTarget(renderer.get(),texture.get())) return fail("GPU capture target");
                std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> raw(
                    SDL_RenderReadPixels(renderer.get(),nullptr),SDL_DestroySurface);
                if (!SDL_SetRenderTarget(renderer.get(),nullptr) || !raw) return fail("GPU readback");
                std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> rgba(
                    SDL_ConvertSurface(raw.get(),SDL_PIXELFORMAT_RGBA8888),SDL_DestroySurface);
                if (!rgba || !SDL_SaveBMP(rgba.get(),capture)) return fail("GPU capture");
                capture=nullptr;
            }
        } else
#endif
        {
            if (redrawWorld) level.frame=level.scene.render(pose,shading,nullptr,LevelObjects::all,level.simulation.item_animation_ticks());
            const auto& frame=level.frame;
            if (helmet) prepareHud(pose);
            const auto& pixels = helmet ? helmet->compose(frame.pixels) : frame.pixels;
            if (capture) {
                std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
                    SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA8888,
                                          const_cast<std::uint32_t*>(pixels.data()), width * 4),
                    SDL_DestroySurface);
                if (!surface || !SDL_SaveBMP(surface.get(), capture)) return fail("Frame capture");
                capture = nullptr;
            }
            if (!SDL_RenderClear(renderer.get()) || !vortex::presentation::drawFrame(renderer.get(),texture.get(),pixels.data(),width*sizeof(pixels[0])))
                return fail("Scene texture update");
        }
        level.worldPrepared=true;
        if ((gpu && (!SDL_RenderClear(renderer.get()) ||
            !SDL_RenderTexture(renderer.get(), texture.get(), nullptr, nullptr))) ||
            !SDL_RenderPresent(renderer.get()))
            return fail("Frame presentation");
        if (redrawWorld) level.assets.level.projectiles.presented();
        if (drewUseHand && level.hud) level.hud->presented_use_hand();
        if (level.hud) level.hud->campaign.presented();
        const auto result=level.simulation.game_result();
        if (single_frame || (result && (*result!=2 || !level.hud))) return 0;

    }
}
}

int main(int argc, char** argv)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail("SDL_Init");
    bool single = false, gpu = false, world_only = false;
    auto replay=woe::CampaignReplay::none;
    auto mode=woe::HudMode::search;
    auto shading = woe::Shading::original_static;
    unsigned threads = 0, briefingPage=0, startLevel=0;
    int scale=1;
    std::vector<woe::CameraPose> poses;
    const char* capture = nullptr;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke-test") single = true;
#ifdef WOE_GPU
        else if (arg == "--gpu") gpu=true;
#endif
        else if (arg == "--scale" && i+1<argc) {
            const std::string_view value(argv[++i]);
            if (value.size()!=1 || value[0]<'1' || value[0]>'5') {
                SDL_Log("Expected --scale 1 through 5"); return 1;
            }
            scale=value[0]-'0';
        }
        else if (arg=="--briefing-page" && i+1<argc) {
            const std::string_view page(argv[++i]);
            if (page!="1" && page!="2") { SDL_Log("Expected briefing page 1 or 2"); return 1; }
            briefingPage=page[0]-'0';
        }
        else if (arg=="--replay" && i+1<argc) {
            try { replay=woe::campaign_replay(argv[++i]); }
            catch (const std::invalid_argument& e) { SDL_Log("%s",e.what()); return 1; }
        }
        else if (arg == "--automap") mode=woe::HudMode::automap;
        else if (arg == "--world-only") world_only = true;
        else if (arg == "--unshaded") shading = woe::Shading::unshaded;
        else if (arg == "--serial") threads = 1;
        else if (arg == "--pose" && i + 1 < argc) {
            const std::string_view name(argv[++i]);
            poses = woe::test_poses(name);
            startLevel = name == "alien-key" ? 10 : name == "drift-008" ? 8 : name == "subducator" ? 5 : 0;
            if (poses.empty() && name != "initial") { SDL_Log("Unknown test pose"); return 1; }
        }
        else if (arg == "--capture" && i + 1 < argc) capture = argv[++i];
        else { SDL_Log("Usage: WrathOfEarthRE [--replay 000-mentor|000-actor-door|000-cards|002-explosions|003-exit|003-alt|00B-final|005-impact|005-defeat|005-module|005-weapons|005-salvo|009-medipack|009-artifact] [--pose initial|rad-out|subducator|alien-key|drift-008|mine-entrance|79.5,3.5|25.5,19.5|door-vertical|door-lateral|switch|field|controls] [--scale 1..5] [--serial] [--world-only] [--automap] [--unshaded] [--gpu] [--smoke-test [--briefing-page 1|2]] [--capture file.bmp]"); return 1; }
    }
    if (briefingPage && (!single || world_only || startLevel!=0)) { SDL_Log("--briefing-page requires a HUD smoke test"); return 1; }
    if (replay!=woe::CampaignReplay::none) {
        if (single || world_only || !poses.empty()) { SDL_Log("--replay requires live HUD play"); return 1; }
        startLevel=woe::replay_level(replay);
    }
    int result = 1;
    try { result = run(scale,gpu,world_only,mode,shading, single, briefingPage, threads, capture, startLevel, poses,replay); }
    catch (const std::exception& e) { SDL_Log("%s", e.what()); }
    SDL_Quit();
    return result;
}
