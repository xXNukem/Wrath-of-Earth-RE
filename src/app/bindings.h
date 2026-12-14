#pragma once

#include "render/hud_state.h"

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace woe {
// Translate physical input at the application boundary. The original logical
// keys retain their HUD-dependent meanings and deterministic replay semantics.
// The order is part of the native settings format. Append new actions at the end.
class Bindings {
    struct Action {
        const char* label;
        int logical;
    };
    static constexpr Action defaults_[] = {
        {"Move forward", SDL_SCANCODE_W},
        {"Back or scan", SDL_SCANCODE_S},
        {"Strafe left", SDL_SCANCODE_A},
        {"Right or drop", SDL_SCANCODE_D},
        {"Turn left", SDL_SCANCODE_LEFT},
        {"Turn right", SDL_SCANCODE_RIGHT},
        {"Forward or up", SDL_SCANCODE_UP},
        {"Back or down", SDL_SCANCODE_DOWN},
        {"Run", SDL_SCANCODE_LSHIFT},
        {"Run 2", SDL_SCANCODE_RSHIFT},
        {"Strafe", SDL_SCANCODE_LALT},
        {"Strafe 2", SDL_SCANCODE_RALT},
        {"Interact", SDL_SCANCODE_SPACE},
        {"Fire", SDL_SCANCODE_LCTRL},
        {"Fire 2", SDL_SCANCODE_RCTRL},
        {"Talk", SDL_SCANCODE_T},
        {"Pick up", SDL_SCANCODE_P},
        {"Use item", SDL_SCANCODE_U},
        {"HUD modifier", SDL_SCANCODE_TAB},
        {"Search", SDL_SCANCODE_F1},
        {"Attack", SDL_SCANCODE_F2},
        {"Weapons", SDL_SCANCODE_F3},
        {"Inventory", SDL_SCANCODE_F4},
        {"Systems", SDL_SCANCODE_F5},
        {"Automap", SDL_SCANCODE_F6},
        {"Power save", SDL_SCANCODE_F7},
        {"Infrared", SDL_SCANCODE_F8},
        {"Last message", SDL_SCANCODE_F9},
        {"Music", SDL_SCANCODE_F10},
        {"Contrast up", SDL_SCANCODE_PAGEUP},
        {"Contrast down", SDL_SCANCODE_PAGEDOWN},
        {"Next panel", SDL_SCANCODE_INSERT},
        {"Prev panel", SDL_SCANCODE_DELETE},
        {"Map mark", SDL_SCANCODE_M},
        {"Map clear", SDL_SCANCODE_C},
        {"Map center", SDL_SCANCODE_HOME},
        {"Center 2", SDL_SCANCODE_KP_7},
        {"Sonar range", SDL_SCANCODE_R},
        {"Select 1", SDL_SCANCODE_1},
        {"Select 2", SDL_SCANCODE_2},
        {"Select 3", SDL_SCANCODE_3},
        {"Select 4", SDL_SCANCODE_4},
        {"Select 5", SDL_SCANCODE_5},
        {"Select 6", SDL_SCANCODE_6},
        {"Select 7", SDL_SCANCODE_7},
        {"Select 8", SDL_SCANCODE_8},
        {"Select 9", SDL_SCANCODE_9},
        {"Select 10", SDL_SCANCODE_0},
        {"HUD primary", SDL_SCANCODE_COUNT + SDL_BUTTON_LEFT},
        {"HUD secondary", SDL_SCANCODE_COUNT + SDL_BUTTON_RIGHT},
        {"Menu", SDL_SCANCODE_ESCAPE},
        {"Pause", SDL_SCANCODE_BACKSPACE},
    };
    std::array<int, std::size(defaults_)> codes_{};
    bool modern_{};

    struct InstrumentKey {
        const char* label;
        int physical;
        int logical;
        std::optional<HudMode> panel;
    };
    static constexpr InstrumentKey instruments_[] = {
        {"Previous weapon", SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT, HudMode::weapons},
        {"Next weapon", SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, HudMode::weapons},
        {"Weapon up", SDL_SCANCODE_UP, SDL_SCANCODE_UP, HudMode::weapons},
        {"Weapon down", SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, HudMode::weapons},
        {"Previous slot", SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT, HudMode::inventory},
        {"Next slot", SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, HudMode::inventory},
        {"Slot up", SDL_SCANCODE_UP, SDL_SCANCODE_UP, HudMode::inventory},
        {"Slot down", SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, HudMode::inventory},
        {"Confirm item", SDL_SCANCODE_RETURN, SDL_SCANCODE_U, HudMode::inventory},
        {"Use item 2", SDL_SCANCODE_U, SDL_SCANCODE_U, HudMode::inventory},
        {"Drop item 2", SDL_SCANCODE_D, SDL_SCANCODE_G, HudMode::inventory},
        {"Previous system", SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT, HudMode::systems},
        {"Next system", SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, HudMode::systems},
        {"System up", SDL_SCANCODE_UP, SDL_SCANCODE_UP, HudMode::systems},
        {"System down", SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, HudMode::systems},
        {"Pan left", SDL_SCANCODE_LEFT, SDL_SCANCODE_LEFT, HudMode::automap},
        {"Pan right", SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, HudMode::automap},
        {"Pan up", SDL_SCANCODE_UP, SDL_SCANCODE_UP, HudMode::automap},
        {"Pan down", SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, HudMode::automap},
        {"More range", SDL_SCANCODE_EQUALS, SDL_SCANCODE_KP_PLUS, HudMode::automap},
        {"Less range", SDL_SCANCODE_MINUS, SDL_SCANCODE_KP_MINUS, HudMode::automap},
        {"More range 2", SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_KP_PLUS, HudMode::automap},
        {"Less range 2", SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_KP_MINUS, HudMode::automap},
        {"HUD primary", SDL_SCANCODE_COUNT + SDL_BUTTON_LEFT, SDL_SCANCODE_LCTRL, {}},
        {"Compact HUD", SDL_SCANCODE_K, SDL_SCANCODE_K, {}},
    };
    std::array<int, std::size(instruments_)> panelCodes_{};

    static bool shared(std::size_t row, std::optional<HudMode> mode) {
        if (!mode) return row >= 17;
        if (row >= 33 && row <= 37) return mode == HudMode::automap;
        if (row >= 38 && row <= 47)
            return mode == HudMode::inventory || (mode == HudMode::systems && row < 46) ||
                   ((mode == HudMode::weapons || mode == HudMode::attack) && row < 45);
        return row >= 17;
    }
    bool available(std::size_t index, int physical) const {
        const auto mode = instruments_[index].panel;
        for (std::size_t row = 0; row < size(); ++row)
            if (shared(row, mode) && codes_[row] == physical) return false;
        for (std::size_t i = 0; i < panelCodes_.size(); ++i)
            if (index != i && panelCodes_[i] == physical &&
                (!mode || !instruments_[i].panel || instruments_[i].panel == mode)) return false;
        return true;
    }

    Action action_at(std::size_t row) const {
        const auto action = defaults_[row];
        if (modern_) {
            switch (action.logical) {
            case SDL_SCANCODE_UP: return {"Forward 2", SDL_SCANCODE_UP};
            case SDL_SCANCODE_DOWN: return {"Back 2", SDL_SCANCODE_DOWN};
            case SDL_SCANCODE_TAB: return {"HUD interaction", SDL_SCANCODE_TAB};
            case SDL_SCANCODE_S: return {"Move back", SDL_SCANCODE_S};
            case SDL_SCANCODE_D: return {"Strafe right", SDL_SCANCODE_D};
            case SDL_SCANCODE_KP_7: return {"Map scan", SDL_SCANCODE_X};
            case SDL_SCANCODE_COUNT + SDL_BUTTON_LEFT: return {"Drop item", SDL_SCANCODE_G};
            case SDL_SCANCODE_COUNT + SDL_BUTTON_RIGHT: return {"Hold cursor", action.logical};
            default: break;
            }
        }
        return action;
    }

public:
    Bindings() {
        for (std::size_t i = 0; i < size(); ++i) codes_[i] = defaults_[i].logical;
    }
    // The logical controls used by diagnostic replays predate the pause menu.
    // HELP.EXE +4136Eh assigns the physical F10 key to the in-game menu.
    static Bindings interactive() {
        Bindings result;
        for (std::size_t i = 0; i < size(); ++i) {
            if (defaults_[i].logical == SDL_SCANCODE_F10) result.codes_[i] = SDL_SCANCODE_F11;
            if (defaults_[i].logical == SDL_SCANCODE_BACKSPACE) result.codes_[i] = SDL_SCANCODE_F10;
        }
        return result;
    }
    static Bindings modern() {
        auto result = interactive();
        result.modern_ = true;
        for (std::size_t i = 0; i < size(); ++i) {
            switch (result.action_at(i).logical) {
            case SDL_SCANCODE_SPACE: result.codes_[i] = SDL_SCANCODE_E; break;
            case SDL_SCANCODE_U: result.codes_[i] = SDL_SCANCODE_Q; break;
            case SDL_SCANCODE_LCTRL: result.codes_[i] = mouse(SDL_BUTTON_LEFT); break;
            case SDL_SCANCODE_G: result.codes_[i] = SDL_SCANCODE_G; break;
            case SDL_SCANCODE_X: result.codes_[i] = SDL_SCANCODE_X; break;
            default: break;
            }
        }
        for (std::size_t i = 0; i < result.panelCodes_.size(); ++i)
            result.panelCodes_[i] = instruments_[i].physical;
        // The unshifted plus and minus on Spanish keyboards occupy different keys.
        if (SDL_WasInit(SDL_INIT_VIDEO)) {
            for (auto& key : result.panelCodes_) {
                if (key != SDL_SCANCODE_EQUALS && key != SDL_SCANCODE_MINUS) continue;
                const auto local = SDL_GetScancodeFromKey(key == SDL_SCANCODE_EQUALS ? SDLK_PLUS : SDLK_MINUS, nullptr);
                if (local != SDL_SCANCODE_UNKNOWN && local < SDL_SCANCODE_NONUSBACKSLASH) {
                    const int previous = key;
                    key = local;
                    if (!result.valid()) key = previous;
                }
            }
        }
        return result;
    }
    bool is_modern() const { return modern_; }
    const char* description(std::size_t row) const {
        if (row < size()) return action_at(row).label;
        return row < count() ? instruments_[row - size()].label : "";
    }
    std::size_t count() const { return size() + (modern_ ? panelCodes_.size() : 0); }
    static constexpr std::size_t size() { return std::size(defaults_); }
    static constexpr int mouse(Uint8 button) { return SDL_SCANCODE_COUNT + button; }
    static const char* label(std::size_t row) { return row < size() ? defaults_[row].label : ""; }
    int code(std::size_t row) const { return row < size() ? codes_.at(row) : panelCodes_.at(row - size()); }

    static bool valid(int physical) {
        if (physical >= mouse(SDL_BUTTON_LEFT) && physical <= mouse(SDL_BUTTON_X2)) return true;
        if (physical <= SDL_SCANCODE_UNKNOWN || physical >= SDL_SCANCODE_RESERVED) return false;
        const auto* name = SDL_GetScancodeName(static_cast<SDL_Scancode>(physical));
        return name && *name;
    }
    bool valid() const {
        for (auto it = codes_.begin(); it != codes_.end(); ++it) {
            if (!valid(*it) || std::find(codes_.begin(), it, *it) != it) return false;
        }
        if (modern_) {
            for (std::size_t i = 0; i < panelCodes_.size(); ++i)
                if (!valid(panelCodes_[i]) || !available(i, panelCodes_[i])) return false;
        }
        return true;
    }

    // Settings are checked as a complete profile, so swaps never depend on file order.
    bool restore(const std::vector<int>& keys) {
        if (keys.size() != count() && keys.size() != size()) return false;
        auto next = *this;
        std::copy_n(keys.begin(), size(), next.codes_.begin());
        if (keys.size() == count()) {
            std::copy(keys.begin() + size(), keys.end(), next.panelCodes_.begin());
        } else {
            // A WOE2/3 user may have moved a shared action onto a new HUD default.
            for (std::size_t i = 0; i < panelCodes_.size(); ++i) {
                if (next.available(i, next.panelCodes_[i])) continue;
                for (int key = SDL_SCANCODE_A; key < SDL_SCANCODE_RESERVED; ++key)
                    if (valid(key) && next.available(i, key)) { next.panelCodes_[i] = key; break; }
            }
        }
        if (!next.valid()) return false;
        *this = next;
        return true;
    }

    std::string name(std::size_t row) const {
        const int physical = code(row);
        if (physical > SDL_SCANCODE_COUNT) return "Mouse " + std::to_string(physical - SDL_SCANCODE_COUNT);
        const auto key = static_cast<SDL_Scancode>(physical);
        if (SDL_WasInit(SDL_INIT_VIDEO)) {
            const auto symbol = SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false);
            if (symbol == SDLK_PLUS || (key == SDL_SCANCODE_EQUALS && symbol == SDLK_EQUALS)) return "Plus";
            if (symbol == SDLK_MINUS) return "Minus";
        }
        if (key == SDL_SCANCODE_EQUALS) return "Plus";
        if (key == SDL_SCANCODE_MINUS) return "Minus";
        return SDL_GetScancodeName(key);
    }

    // Swapping preserves a way to trigger both actions, including menu access.
    bool assign(std::size_t row, int physical) {
        if (row >= count() || !valid(physical)) return false;
        auto next = *this;
        if (row < size()) {
            auto& codes = next.codes_;
            const auto other = std::find(codes.begin(), codes.end(), physical);
            if (other != codes.end()) std::swap(*other, codes[row]);
            else codes[row] = physical;
        } else {
            next.panelCodes_[row - size()] = physical;
        }
        if (!next.valid()) return false;
        *this = next;
        return true;
    }

    int instrument(int physical, HudMode mode) const {
        for (std::size_t i = 0; i < panelCodes_.size(); ++i)
            if ((!instruments_[i].panel || instruments_[i].panel == mode) && panelCodes_[i] == physical)
                return instruments_[i].logical;
        for (std::size_t i = 0; i < size(); ++i)
            if (shared(i, mode) && codes_[i] == physical) return action_at(i).logical;
        return SDL_SCANCODE_UNKNOWN;
    }

    int action(int physical) const {
        const auto it = std::find(codes_.begin(), codes_.end(), physical);
        if (it == codes_.end()) return SDL_SCANCODE_UNKNOWN;
        return action_at(std::size_t(it - codes_.begin())).logical;
    }
};
}
