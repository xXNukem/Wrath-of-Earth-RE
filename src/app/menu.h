#pragma once

#include "app/preferences.h"
#include "resources/menu_art.h"

#include <SDL3/SDL_render.h>
#include <vortex/input/sdl_input.h>
#include <vortex/platform/sdl_presentation.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace woe {
class GameAudio;
class Helmet;
struct HudResources;
struct PlaySession;
class RscArchive;

enum class MenuAction { quit, start, resume, save, load, title, demo, reopen };

class Menu {
public:
    Menu(SDL_Renderer*, vortex::input::SDLInput&, RscArchive&, Helmet&, Preferences&,
         GameAudio*, std::filesystem::path directory);
    MenuAction show(bool playing);
    bool opening(bool newGame);
    bool guide(const PlaySession&);
    bool loading(unsigned percent);
    void persist();
    void message(const std::string&);
    std::filesystem::path slot;
    std::string name;
private:
    SDL_Renderer* renderer_;
    vortex::input::SDLInput& input_;
    RscArchive& archive_;
    Helmet& helmet_;
    const HudResources& resources_;
    Preferences& settings_;
    GameAudio* audio_;
    std::filesystem::path directory_;
    MenuArt art_;
    vortex::presentation::FrameTarget page_;
    int progress_ = -1;
    int cursorX_ = 159, cursorY_ = 119;
    bool quit_{}, changedDisplay_{}, skipped_{};

    void enter();
    int choose(const std::vector<std::string>& labels, int initial = 0, MenuPage page = MenuPage::list,
               bool capture = false, bool editing = false, bool adjust = false);
    bool slots(bool save);
    void options();
    std::string tr(std::string_view label) const;
    void language();
    void video();
    int direction_=1;
    void controls();
};
}
