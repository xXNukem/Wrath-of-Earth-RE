#pragma once

#include "app/preferences.h"
#include "resources/menu_art.h"

#include <vortex/input/sdl_input.h>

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
class Video;
struct PlayLevel;

enum class MenuAction { quit, start, resume, save, load, title, demo };

class Menu {
public:
    Menu(Video&, vortex::input::SDLInput&, RscArchive&, Helmet&, Preferences&,
         GameAudio*, std::filesystem::path directory, std::filesystem::path executable);
    MenuAction show(PlayLevel* level);
    bool opening(bool newGame);
    bool guide(const PlaySession&);
    bool loading(unsigned percent);
    void message(const std::string&);
    std::filesystem::path slot;
    std::string name;
private:
    Video& video_;
    vortex::input::SDLInput& input_;
    RscArchive& archive_;
    Helmet& helmet_;
    const HudResources& resources_;
    Preferences& settings_;
    GameAudio* audio_;
    std::filesystem::path directory_, executable_;
    MenuArt art_;
    int progress_ = -1;
    int cursorX_ = 159, cursorY_ = 119;
    bool quit_{}, skipped_{};

    void enter();
    int choose(const std::vector<std::string>& labels, int initial = 0, MenuPage page = MenuPage::list,
               bool capture = false, bool editing = false, bool adjust = false);
    bool slots(bool save);
    void persist();
    void options(PlayLevel*);
    std::string tr(std::string_view label) const;
    void language();
    void video(PlayLevel*);
    int direction_=1;
    void controls();
};
}
