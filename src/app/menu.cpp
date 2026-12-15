#include "app/menu.h"

#include "app/campaign_presentation.h"
#include "app/demo.h"
#include "app/diagnostics.h"
#include "app/game_audio.h"
#include "app/play_input.h"
#include "app/save_slot.h"
#include "app/video.h"
#include "localization/catalog.h"
#include "render/helmet.h"
#include "player/player_motion.h"
#include "resources/hud_resources.h"
#include "resources/sound.h"

#include <SDL3/SDL.h>
#include <vortex/core/graphics/frame_operations.h>
#include <vortex/platform/sdl_presentation.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace woe {
namespace {
constexpr int cancel = -1, timeout = -2;
constexpr std::uint64_t second = 1000000000;
using vortex::input::PumpStatus;

void present(vortex::presentation::FrameTarget& output, const std::vector<std::uint32_t>& pixels) {
    if (!output.present(&pixels)) throw std::runtime_error(SDL_GetError());
}

template<class Handle, class Tick, class Draw>
PumpStatus playback(vortex::input::SDLInput& input, GameAudio* audio, Handle handle, Tick tick, Draw draw) {
    MotionClock clock;
    clock.reset(SDL_GetTicksNS());
    bool active = true;
    while (active) {
        const auto status = vortex::input::pollWindow(input.windowId(),[&](SDL_Event& e) {
            input.handleEvent(e,false);
            if (!input.focused()) return true;
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) return handle(e.key.scancode);
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) return handle(SDL_SCANCODE_UNKNOWN);
            return true;
        });
        if (status == PumpStatus::quit || status == PumpStatus::stopped) return status;
        if (audio) audio->pause(!input.focused());
        if (!input.focused()) {
            clock.rebase(SDL_GetTicksNS());
            SDL_Delay(10);
            continue;
        }
        clock.run(SDL_GetTicksNS(),second,[]{return 1u;},[&](unsigned) {
            active = tick();
            return active;
        });
        draw();
    }
    return PumpStatus::ready;
}
}

Menu::Menu(Video& video, vortex::input::SDLInput& input, RscArchive& archive,
           Helmet& helmet, Preferences& settings, GameAudio* audio,
           std::filesystem::path directory, std::filesystem::path executable)
    : video_(video), input_(input), archive_(archive), helmet_(helmet), resources_(helmet.resources()), settings_(settings),
      audio_(audio), directory_(std::move(directory)), executable_(std::move(executable)),
      art_(archive,executable_,resources_.cursors[6]) {
    helmet_.language(settings_.language);
}

std::string Menu::tr(std::string_view label) const {
    return localization::ui(settings_.language,label);
}

void Menu::enter() {
    input_.releaseRelativeMouse();
    input_.invalidateContext();
    SDL_HideCursor();
    if (!video_.page_target().prepareLogical(video_.renderer(),320,240)) throw std::runtime_error(SDL_GetError());
}

bool Menu::opening(bool newGame) {
    vortex::presentation::RenderState guard(video_.renderer());
    enter();
    skipped_ = false;
    CampaignPresentation movie(archive_,resources_.scrollPalette,resources_.defeat,&resources_);
    if (audio_) movie.onSound = [this](Sound sound) { audio_->play(sound); };
    std::vector<std::uint32_t> pixels(320*240,255u);
    constexpr std::array<char,6> intro{'0','1','2','C','6','5'};
    for (char scene : intro) {
        if (newGame) scene = '4';
        if (scene == 'C') movie.scroll(true);
        else movie.movie(sound_key('A',scene),scene == '0' ? 10 : 20);
        const auto status = playback(input_,audio_,[](SDL_Scancode){ return false; },[&] {
            movie.tick();
            return movie.active();
        },[&] {
            if (movie.has_image()) {
                const auto& image = movie.image();
                if (const auto* table = movie.transform()) {
                    vortex::applyChannelTables(image.data(),pixels.data(),pixels.size(),*table);
                    present(video_.page_target(),pixels);
                } else present(video_.page_target(),image);
            } else present(video_.page_target(),pixels);
            movie.presented();
        });
        if (status == PumpStatus::quit) { quit_=true; return false; }
        if (status == PumpStatus::stopped) { skipped_=true; return true; }
        if (newGame) break;
    }
    return true;
}

bool Menu::guide(const PlaySession& session) {
    vortex::presentation::RenderState guard(video_.renderer());
    enter();
    DemoGuide guide(archive_,resources_,executable_,session.lighting.get(),&session.random);
    if (audio_) {
        audio_->volume(settings_.effects,settings_.music,true);
        guide.onSound = [this](Sound sound) { audio_->play(sound); };
    }
    const auto status = playback(input_,audio_,[&](SDL_Scancode key) {
        guide.key(key);
        return true;
    },[&] { return guide.tick(); },[&] { present(video_.page_target(),guide.image()); });
    if (status == PumpStatus::quit) quit_=true;
    return !quit_;
}

int Menu::choose(const std::vector<std::string>& labels, int initial, MenuPage page, bool capture, bool editing, bool adjust) {
    direction_=1;
    if (quit_) return cancel;
    // End the modal presentation before any video change can retire its renderer.
    vortex::presentation::RenderState guard(video_.renderer());
    enter();
    const int count = int(labels.size());
    const auto bounds = menu_bounds(page,count);
    const int top = bounds.y;
    int row = initial;
    std::optional<int> result;
    MotionClock clock;
    clock.reset(SDL_GetTicksNS());
    unsigned idle = 0;
    const auto sound = [&] {
        if (audio_) audio_->play({sound_key('S','K'),0x3f});
    };
    bool redraw = true;
    while (!result) {
        if (redraw) present(video_.page_target(),art_.draw(labels,row,page,cursorX_,cursorY_));
        redraw = false;
        const auto status = vortex::input::pollWindow(input_.windowId(),[&](SDL_Event& e) {
            input_.handleEvent(e,false);
            if (e.type == SDL_EVENT_WINDOW_EXPOSED) redraw = true;
            if (!input_.focused()) return true;
            const int old = row;
            if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                const auto key = e.key.scancode;
                idle = 0;
                if (key == SDL_SCANCODE_ESCAPE) result = cancel;
                else if (capture) result = key;
                else if (adjust && (key == SDL_SCANCODE_LEFT || key == SDL_SCANCODE_RIGHT)) {
                    direction_=key == SDL_SCANCODE_LEFT ? -1 : 1;
                    result=row;
                }
                else if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER ||
                         (!editing && key == SDL_SCANCODE_SPACE)) result = row;
                else if (editing) {
                    if (key == SDL_SCANCODE_BACKSPACE && !name.empty()) name.pop_back();
                    if (name.size() < 20) {
                        if (key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z) name += char('A'+key-SDL_SCANCODE_A);
                        if (key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_0)
                            name += "1234567890"[key-SDL_SCANCODE_1];
                        if (key == SDL_SCANCODE_SPACE && !name.empty()) name += ' ';
                    }
                    present(video_.page_target(),art_.draw({name+" "},0,page,cursorX_,cursorY_));
                } else if (key == SDL_SCANCODE_UP) row = (row+count-1)%count;
                else if (key == SDL_SCANCODE_DOWN) row = (row+1)%count;
            } else if (e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                const bool click = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                if (capture) {
                    if (click) result = Bindings::mouse(e.button.button);
                } else if (!editing && SDL_ConvertEventToRenderCoordinates(video_.renderer(),&e)) {
                    const float x = click ? e.button.x : e.motion.x;
                    const float y = click ? e.button.y : e.motion.y;
                    cursorX_ = std::clamp(int(x),0,319);
                    cursorY_ = std::clamp(int(y),0,239);
                    redraw = true;
                    const int left = bounds.x;
                    if (click && e.button.button == SDL_BUTTON_RIGHT) result = cancel;
                    else if (x >= left && x < left+bounds.width && y >= top && y < top+22*count) {
                        row = (int(y)-top)/22;
                        if (click) result = row;
                    }
                }
            }
            if (old != row || result) {
                idle = 0;
                redraw = true;
                sound();
            }
            return !result;
        });
        if (status == PumpStatus::quit) { quit_ = true; return cancel; }
        if (audio_) audio_->pause(!input_.focused());
        if (!input_.focused()) clock.rebase(SDL_GetTicksNS());
        if (page == MenuPage::title && !result) {
            clock.run(SDL_GetTicksNS(),second,[]{return 1u;},[&](unsigned){return ++idle < 0x1400;});
            if (idle >= 0x1400) return timeout;
        }
        if (!result && !redraw) SDL_Delay(5);
    }
    return *result;
}

void Menu::controls() {
    for (int item=0;;) {
        item=choose({settings_.modern ? tr("CONTROL SCHEME: MODERN") : tr("CONTROL SCHEME: CLASSIC"),
                     tr("ASSIGN CONTROLS"),tr("MOUSE ")+std::to_string(settings_.sensitivity),
                     tr("RESTORE DEFAULTS"),tr("EXIT")},item,MenuPage::list,false,false,true);
        if (item<0 || item==4) return;
        if (item==0) settings_.modern=!settings_.modern;
        if (item==1) break;
        if (item==2) settings_.sensitivity=(settings_.sensitivity+19+direction_)%20+1;
        if (item==3) settings_.active()=settings_.modern ? Bindings::modern() : Bindings::interactive();
    }
    auto& bindings = settings_.active();
    // Row numbers are the stable settings IDs. The HUD pages can use a
    // movement key because they are dispatched only inside their own panel.
    struct Group { std::string name; std::vector<std::size_t> rows; };
    std::vector<Group> groups{
        {tr("MOVEMENT"), {0,1,2,3,4,5,6,7,8,9,10,11}},
        {tr("COMBAT"), {13,14,20,21}},
        {tr("INTERACTION"), {12,15,16,18,49}},
        {tr("INVENTORY"), {22,17,settings_.modern ? 48u : 3u}},
        {tr("WEAPONS"), {21,38,39,40,41,42,43,44}},
        {tr("AUTOMAP"), {24,33,34,35}},
        {tr("SONAR"), {settings_.modern ? 36u : 1u,37}},
        {tr("SUIT SYSTEMS"), {23,26}},
        {tr("INSTRUMENTS"), {19,25,27,28,29,30,31,32,50,51}}
    };
    if (settings_.modern) {
        groups[2].rows.push_back(75);
        groups[8].rows.push_back(76);
        groups[3].rows.insert(groups[3].rows.end(), {56,57,58,59,60,61,62});
        groups[4].rows.insert(groups[4].rows.end(), {52,53,54,55});
        groups[5].rows.insert(groups[5].rows.end(), {67,68,69,70});
        groups[6].rows.insert(groups[6].rows.end(), {71,72,73,74});
        groups[7].rows.insert(groups[7].rows.end(), {63,64,65,66});
    } else {
        groups[2].rows.push_back(48);
        groups[5].rows.push_back(36);
    }
    for (std::size_t id = 38; id <= 47; ++id) {
        groups[3].rows.push_back(id);
        if (id <= 45) groups[7].rows.push_back(id);
    }
    std::vector<std::string> categories;
    categories.reserve(groups.size() + 1);
    for (const auto& group : groups) categories.push_back(group.name);
    categories.push_back(tr("EXIT"));
    for (int group = 0;;) {
        group = choose(categories, group);
        if (group < 0 || group == int(groups.size())) return;
        const auto& ids = groups[group].rows;
        int first = 0, selected = 0;
        for (;;) {
            std::vector<std::string> list;
            const int rows = std::min(6, int(ids.size()) - first);
            for (int i = 0; i < rows; ++i) {
                const auto id = ids[first+i];
                list.push_back(tr(bindings.description(id)) + "  " + tr(bindings.name(id)));
            }
            list.insert(list.end(), {tr("PREVIOUS"),tr("NEXT"),tr("DEFAULTS"),tr("EXIT")});
            selected = choose(list, selected);
            if (selected < 0 || selected == rows+3) break;
            if (selected < rows) {
                const auto code = choose({tr("PRESS KEY OR BUTTON")},0,MenuPage::list,true);
                if (code != cancel && !bindings.assign(ids[first+selected], code))
                    choose({tr("KEY IN USE OR INVALID")});
            } else if (selected == rows+2) {
                bindings = settings_.modern ? Bindings::modern() : Bindings::interactive();
            } else {
                const int pages = (int(ids.size()) + 5) / 6;
                first = (first/6 + pages + (selected == rows ? -1 : 1)) % pages * 6;
                selected = 0;
            }
        }
    }
}

void Menu::persist() {
    try { settings_.store(directory_/"settings.cfg"); }
    catch (const std::exception& e) {
        SDL_Log("Settings: %s",e.what());
        choose({tr("SETTINGS NOT SAVED")});
    }
}

void Menu::video(PlayLevel* level) {
    auto& p=settings_;
    constexpr const char* ratios[]={"4:3","16:9","21:9","AUTO"};
    int selected=0;
    for (;;) {
        const auto monitor = video_.display_info();
        const auto modes=p.modes(monitor.drawable,monitor.maximum);
        const auto resolution=[&]() -> std::string {
            if (p.scale==1) return tr("ORIGINAL");
            const auto& view = video_.view();
            const auto w=view.tables ? view.width() : 320*p.scale;
            return (p.scale ? "" : tr("MAX "))+std::to_string(w)+"X"+std::to_string(view.canvasRows*view.scale);
        };
        selected=choose({tr("ASPECT  ")+tr(ratios[p.aspect]),tr("SIZE  ")+resolution(),
            p.automatic ? tr("RENDERER  AUTO") + (video_.gpu() ? " GPU" : " CPU") :
                          video_.gpu() ? tr("RENDERER  VORTEX GPU") : tr("RENDERER  VORTEX CPU"),
            p.vsync ? tr("VSYNC  ON") : tr("VSYNC  OFF"),
            p.fov ? tr("FOV  ")+std::to_string(p.fov) : tr("FOV  ORIGINAL"),
            p.helmetFrame ? tr("HELMET FRAME: ON") : tr("HELMET FRAME: OFF"),
            p.fullscreen ? tr("FULLSCREEN") : tr("WINDOW"),tr("EXIT")},selected,MenuPage::list,false,false,true);
        if (selected<0 || selected==7) return;
        const auto cycle=[&](int value,int count){ return (value+count+direction_)%count; };
        switch (selected) {
        case 0: {
            p.aspect=cycle(p.aspect,4);
            const auto available=p.modes(monitor.drawable,monitor.maximum);
            if (p.scale && p.scale>available[available.size()-2]) p.scale=available[available.size()-2];
            break;
        }
        case 1: {
            const auto current=std::find(modes.begin(),modes.end(),p.scale);
            p.scale=modes[cycle(int(current-modes.begin()),int(modes.size()))];
            break;
        }
        case 2: {
#ifdef WOE_GPU
            const int backend=cycle(p.automatic ? 0 : p.gpu ? 2 : 1,3);
#else
            const int backend=p.automatic ? 1 : 0;
#endif
            p.automatic=backend==0;
            p.gpu=backend==2;
            break;
        }
        case 3: p.vsync=!p.vsync; break;
        case 4: {
            const int step=cycle(p.fov ? (p.fov-55)/5 : 0,14);
            p.fov=step ? 55+5*step : 0;
            break;
        }
        case 5: p.helmetFrame=!p.helmetFrame; break;
        case 6: p.fullscreen=!p.fullscreen; break;
        }
        try {
            video_.apply(p, input_, helmet_, level);
        } catch (const std::exception& e) {
            notify_error(tr("DISPLAY ERROR") + "\n" + e.what(), video_.window());
            continue;
        }
        persist();
    }
}

void Menu::language() {
    int selected = int(settings_.language);
    for (;;) {
        selected = choose({"English","Español",settings_.subtitles ? tr("SUBTITLES: ON") : tr("SUBTITLES: OFF"),
                           tr("EXIT")},selected,MenuPage::list,false,false,true);
        if (selected < 0 || selected == 3) return;
        if (selected == 2) settings_.subtitles = !settings_.subtitles;
        else settings_.select(static_cast<Language>(selected));
        helmet_.language(settings_.language);
    }
}

void Menu::options(PlayLevel* level) {
    auto& p = settings_;
    int selected=0;
    for (;;) {
        selected=choose({tr("CONTROLS"),tr("VIDEO OPTIONS"),tr("MUSIC ")+std::to_string(p.music*10),
            tr("SOUND FX ")+std::to_string(p.effects*10),p.intro ? tr("INTRO ON") : tr("INTRO OFF"),tr("LANGUAGE"),tr("EXIT")},
            selected,MenuPage::list,false,false,true);
        if (selected<0 || selected==6) break;
        switch (selected) {
        case 0: controls(); break;
        case 1: video(level); break;
        case 2: p.music=(p.music+11+direction_)%11; break;
        case 3: p.effects=(p.effects+11+direction_)%11; break;
        case 4: p.intro=!p.intro; break;
        case 5: language(); break;
        }
        if (audio_) audio_->volume(p.effects,p.music);
    }
    persist();
}

bool Menu::slots(bool save) {
    std::vector<std::string> labels;
    labels.reserve(7);
    for (unsigned i=0; i<6; ++i)
        labels.push_back(slot_label(directory_/("slot"+std::to_string(i)+".woe"),tr("EMPTY"),tr("DAMAGED")));
    labels.push_back(tr("CANCEL"));
    const int choice = choose(labels);
    if (choice < 0 || choice == 6) return false;
    slot = directory_/("slot"+std::to_string(choice)+".woe");
    if (!save) return true;
    name.clear();
    return choose({tr("ENTER NAME")},0,MenuPage::list,false,true) == 0 && !name.empty();
}

bool Menu::loading(unsigned percent) {
    if (!percent || int(percent) != progress_) {
        vortex::presentation::RenderState guard(video_.renderer());
        enter();
        progress_ = int(percent);
        present(video_.page_target(),art_.draw({tr("LOADING ")+std::to_string(percent)},0,MenuPage::list,cursorX_,cursorY_));
    }
    const auto status = vortex::input::pollWindow(input_.windowId(),[&](SDL_Event& e) {
        input_.handleEvent(e,false);
        return e.type != SDL_EVENT_KEY_DOWN || e.key.scancode != SDL_SCANCODE_ESCAPE;
    });
    if (status == PumpStatus::quit) quit_ = true;
    return !quit_ && status != PumpStatus::stopped;
}

void Menu::message(const std::string& text) {
    choose({tr(text)});
}

MenuAction Menu::show(PlayLevel* level) {
    const bool playing = level != nullptr;
    if (audio_) audio_->volume(settings_.effects,settings_.music,true);
    while (!quit_) {
        const int choice = playing ?
            choose({tr("RESUME GAME"),tr("GAME OPTIONS"),tr("NEW GAME"),tr("SAVE GAME"),tr("LOAD GAME"),tr("QUIT GAME")}) :
            choose({tr("NEW GAME"),tr("LOAD GAME"),tr("GAME OPTIONS"),tr("INTRO SEQUENCE"),tr("QUIT TO DOS")},0,MenuPage::title);
        if (quit_) return MenuAction::quit;
        if (playing && choice <= 0) return MenuAction::resume;
        if (!playing && choice == cancel) continue;
        if (choice == (playing ? 2 : 0)) {
            const int sex = choose({tr("MALE"),tr("FEMALE")},int(settings_.female),MenuPage::suits);
            if (sex < 0) continue;
            const int difficulty = choose({tr("EASY"),tr("STANDARD"),tr("DIFFICULT")},int(settings_.difficulty)-1,MenuPage::difficulty);
            if (difficulty < 0) continue;
            settings_.difficulty = unsigned(difficulty+1);
            settings_.female = sex != 0;
            persist();
            return MenuAction::start;
        }
        if (choice == (playing ? 4 : 1)) {
            if (slots(false)) return MenuAction::load;
        } else if (choice == (playing ? 1 : 2)) {
            options(level);
        } else if (!playing && (choice == 3 || choice == timeout)) {
            if (!opening(false)) return MenuAction::quit;
            if (choice == timeout && !skipped_) return MenuAction::demo;
        } else if (playing && choice == 3) {
            if (slots(true)) return MenuAction::save;
        } else if (choose({playing ? tr("QUIT GAME") : tr("QUIT TO DOS"),tr("CANCEL")}) == 0) {
            return playing ? MenuAction::title : MenuAction::quit;
        }
    }
    return MenuAction::quit;
}
}
