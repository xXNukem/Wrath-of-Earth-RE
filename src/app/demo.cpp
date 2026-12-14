#include "app/demo.h"

#include "app/campaign_presentation.h"
#include "app/play_input.h"
#include "localization/catalog.h"
#include "localization/font.h"
#include "resources/dos_data.h"
#include "resources/hud_resources.h"
#include "resources/hud_screen.h"
#include "resources/rsc_archive.h"

#include <SDL3/SDL_scancode.h>

#include <vortex/core/graphics/channel_fade.h>
#include <vortex/core/graphics/indexed_blit.h>
#include <vortex/core/graphics/indexed_material.h>
#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/graphics/indexed_palette.h>
#include <vortex/core/graphics/pixel_canvas.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace woe {
namespace {
constexpr std::size_t recordingSize = 32054;

// 15D2h–16C0h unpacks the low bits into GS:9934h in reverse action order.
constexpr std::array<SDL_Scancode,22> actions{
    SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN,
    SDL_SCANCODE_LSHIFT, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_SPACE, SDL_SCANCODE_TAB,
    SDL_SCANCODE_LALT, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_F7, SDL_SCANCODE_F6,
    SDL_SCANCODE_F5, SDL_SCANCODE_F4, SDL_SCANCODE_F3, SDL_SCANCODE_F2,
    SDL_SCANCODE_F1, SDL_SCANCODE_LCTRL, SDL_SCANCODE_DOWN, SDL_SCANCODE_UP,
    SDL_SCANCODE_RIGHT, SDL_SCANCODE_LEFT
};

constexpr unsigned available_actions() {
    unsigned used = 0;
    for (std::size_t bit = 0; bit < actions.size(); ++bit)
        if (actions[bit] != SDL_SCANCODE_UNKNOWN) used |= 1u << bit;
    return used;
}

unsigned buttons(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    return dos_data::word(bytes, offset + 3) | (unsigned(bytes.at(offset + 5)) << 16);
}
}

Demo::Demo(RscArchive& archive) : Demo(archive.read("00.DAT", 0, recordingSize + 1)) {}

Demo::Demo(std::vector<std::uint8_t> recording) : bytes_(std::move(recording)) {
    if (bytes_.size() != recordingSize || dos_data::word(bytes_,0) != 2 ||
        dos_data::word(bytes_,2) || bytes_[4] || bytes_[5] != 1 || dos_data::word(bytes_,6))
        throw std::runtime_error("Unexpected 00.DAT header or length");
    // 15A6h sets the exit flag at end-16 but still consumes that record.
    // The following, unused six bytes begin with FFh.
    if (bytes_[bytes_.size()-stride] != 0xff)
        throw std::runtime_error("Missing 00.DAT terminator");
    for (auto pos = header; pos < bytes_.size()-stride; pos += stride) {
        const auto ticks = dos_data::word(bytes_, pos+1);
        if (bytes_[pos] >= 128 || ticks < 8 || ticks > 33 || (buttons(bytes_,pos) & ~available_actions()))
            throw std::runtime_error("Invalid 00.DAT record");
        duration_ += ticks;
    }
}

void Demo::dispatch(PlaySimulation& simulation) {
    const auto held = buttons(bytes_, cursor_);
    const auto previous = cursor_ == header ? 0u : buttons(bytes_, cursor_-stride);
    for (std::size_t bit = 0; bit < actions.size(); ++bit) {
        const auto mask = 1u << bit;
        if (!((held ^ previous) & mask)) continue;
        // 184Eh samples a held trigger once, after weapon cooling.
        if (actions[bit] == SDL_SCANCODE_LCTRL) simulation.demo_trigger((held & mask) != 0);
        else simulation.key(actions[bit], (held & mask) != 0);
    }

    // GS:9948h is the most recent scan code, not a held direction. Dispatch
    // only changes of the additional panel commands present in this recording.
    const auto scan = bytes_[cursor_];
    if (cursor_ != header && scan == bytes_[cursor_ - stride]) return;
    SDL_Scancode key = SDL_SCANCODE_UNKNOWN;
    if (scan >= 2 && scan <= 9) key = static_cast<SDL_Scancode>(SDL_SCANCODE_1 + scan - 2);
    if (scan == 0x1f) key = SDL_SCANCODE_S;
    if (scan == 0x19) key = SDL_SCANCODE_P;
    if (key != SDL_SCANCODE_UNKNOWN) {
        simulation.key(key, true);
        simulation.key(key, false);
    }
}

bool Demo::advance(PlaySimulation& simulation, std::uint64_t nowNs) {
    if (finished_) return false;
    if (!running_) {
        clock_.rebase(nowNs);
        running_ = true;
    }
    clock_.run(nowNs, 1000000000, [&] { return dos_data::word(bytes_, cursor_+1); },
        [&](std::uint16_t ticks) {
            dispatch(simulation);
            cursor_ += stride;
            finished_ = !simulation.advance_demo(ticks) || cursor_ == bytes_.size()-stride;
            return !finished_;
        });
    return !finished_;
}

DemoGuide::DemoGuide(RscArchive& archive, const HudResources& resources,
                     const std::filesystem::path& executable, const CombatLighting* lighting,
                     const GameRandom* random)
    : resources_(resources), sprites_(decode_sprites(archive.read("9B",0,208734),archive.read("9C",0,753))),
      pixels_(320 * 240), lighting_(lighting ? *lighting : CombatLighting(executable.parent_path())),
      random_(random ? *random : GameRandom(executable.parent_path() / "WOE.RSC")) {
    if (sprites_.size() != 188) throw std::runtime_error("Invalid demo guide sprite bank");
    const auto screen = HudScreen::load(archive,"H1.PCX");
    indices_.assign(screen.indices.begin(),screen.indices.end());
    if (resources_.language == Language::spanish) {
        vortex::IndexedCanvas({0,0,320,240},indices_).fill(174,184,103,13,207);
        std::array<std::uint8_t,256> ink{};
        ink[208] = 1;
        ink[210] = 3;
        const vortex::TextCanvas<std::uint8_t> target{indices_.data(),320,240,320,nullptr,0,ink.data()};
        const auto help = localization::encode("Re Pág Sig.  Esc Salir|Av Pág Anterior");
        target.draw(localization::hud_run(resources_,help),{175,185,7});
    }
    colors_ = vortex::palette::quantize(screen.file_palette,vortex::ChannelEncoding::upperSixBits);
    colors_[0] = {};
    lighting_.advance(0x2710, random_);

    // FS:0571h. Each eight-byte descriptor selects an animation and an
    // FF-terminated string. FE moves from the caption to the body, then down.
    constexpr auto first = 0x571;
    std::array<std::uint8_t,0x1685-first> bytes{};
    std::ifstream exe(executable,std::ios::binary);
    exe.seekg(dos_data::fs_base + first);
    if (!exe.read(reinterpret_cast<char*>(bytes.data()),bytes.size()) ||
        dos_data::dword(bytes,8*entries_.size()) != 0xffffffffu)
        throw std::runtime_error("Missing field guide table");
    std::size_t pos = 0;
    for (auto& entry : entries_) {
        entry.base = dos_data::dword(bytes,pos);
        entry.frames = bytes[pos+4];
        entry.rotates = bytes[pos+5] == 1;
        const auto text = dos_data::word(bytes,pos+6);
        if (!entry.frames || bytes[pos+5] > 1 || entry.base >= sprites_.size() ||
            entry.frames * (entry.rotates ? 8u : 1u) > sprites_.size() - entry.base ||
            text < first + 8*entries_.size() + 4)
            throw std::runtime_error("Invalid field guide descriptor");
        for (std::size_t i = text - first; bytes.at(i) != 0xff; ++i) {
            const auto code = bytes[i];
            if (code >= resources_.glyphs.size() && code != 0xfd && code != 0xfe)
                throw std::runtime_error("Invalid field guide glyph");
            entry.text.push_back(code);
        }
        pos += 8;
    }
}

void DemoGuide::key(SDL_Scancode code) {
    if (phase_ == Phase::show) key_ = code;
}

void DemoGuide::restart_text() {
    cursor_ = visible_ = 0;
    x_ = 47;
    y_ = 142;
    key_ = SDL_SCANCODE_UNKNOWN;
}

void DemoGuide::character() {
    const auto& text = entries_[page_].text;
    if (cursor_ == text.size()) return;
    const auto& label = localization::translate(resources_.language,text);
    const auto count = vortex::TextReveal{unsigned(++cursor_),unsigned(text.size())}.visible(label.size());
    const vortex::TextCanvas<std::uint8_t> target{indices_.data(),320,240,320};
    while (visible_ < count) {
        const auto code = label[visible_++];
        if (code == 0xfe) {
            x_ = 169;
            y_ = y_ == 142 ? 49 : y_ + 7;
            continue;
        }
        const std::string_view token{reinterpret_cast<const char*>(&code),1};
        const auto run = localization::hud_run(resources_,token);
        const auto advance = run.width();
        const int extra = resources_.language == Language::english ? 0 : 2;
        vortex::IndexedCanvas({0,0,320,240},indices_).fill(x_,y_-extra,advance,5+extra,255);
        if (phase_ == Phase::show) target.draw(run,{x_,y_,7});
        x_ += advance;
    }
    // Character chirps and transitions follow the original byte clock.
    if (text[cursor_-1] != 0xfe && onSound) onSound({sound_key('S','L'),0x3f});
}

void DemoGuide::portrait() {
    const auto& entry = entries_[page_];
    const unsigned index = entry.base + (entry.rotates ? angle_ + 8*frame_ : frame_);
    const auto* sprite = sprites_.at(index).data();
    // 0F81h reveals rows top down, 125Dh removes them bottom up. Each row
    // spends 64 scan steps in the single-ink silhouette before full color.
    const int visible = std::min(64u, scan_ + unsigned(phase_ == Phase::show));
    const int normal = std::clamp(int(scan_)-64+int(phase_ == Phase::show),0,64);
    const auto copy = [&](int start, int count, const std::uint8_t* table) {
        if (count && !vortex::blitIndexed(sprite,64,64,64,{0,start,64,count},indices_.data(),
                                          320,240,320,{53,38+start,64,count},-1,{false,false,table}))
            throw std::runtime_error("Failed guide portrait composition");
    };
    static const auto silhouette = [] {
        std::array<std::uint8_t,256> ink{};
        ink.fill(1);
        ink[0] = 0;
        return ink;
    }();
    copy(0,normal,nullptr);
    copy(normal,visible-normal,silhouette.data());
    vortex::IndexedCanvas({0,0,320,240},indices_).fill(53,38+visible,64,64-visible,0);
}

bool DemoGuide::tick() {
    if (phase_ == Phase::done) return false;
    ++ticks_;
    if (!presentation_detail::sample_retrace(retraces_)) return true;
    dirty_ = true;
    if (phase_ == Phase::fadeIn || phase_ == Phase::fadeOut) {
        if (phase_ == Phase::fadeOut) {
            if (!--light_) phase_ = Phase::done;
        } else if (++light_ == 25) {
            phase_ = Phase::show;
            ticks_ = 0;
        }
        return phase_ != Phase::done;
    }
    const auto& entry = entries_[page_];
    portrait();
    character();
    // 1065h samples the PIT counter at retrace and discards overshoot.
    const auto elapsed = ticks_;
    if (vortex::consumeSampleInterval(ticks_,32)) {
        lighting_.advance(static_cast<std::uint16_t>(elapsed), random_);
        if (phase_ == Phase::show || scan_) {
            ++age_;
            ++turns_;
            if (++frame_ == entry.frames) {
                frame_ = 0;
                if (turns_ >= 3) {
                    turns_ = 0;
                    angle_ = (angle_+1) % 8;
                }
            }
        }
    }
    if (phase_ == Phase::erase) {
        if (scan_) --scan_;
        if (!scan_ && cursor_ == entry.text.size()) {
            phase_ = Phase::show;
            page_ = next_;
            frame_ = age_ = turns_ = 0;
            restart_text();
        }
        return true;
    }
    if (scan_ < 128) ++scan_;
    if (cursor_ < entry.text.size()) return true;
    const bool automatic = age_ > 200;
    if ((automatic && page_ + 1 == entries_.size()) || key_ == SDL_SCANCODE_ESCAPE) {
        phase_ = Phase::fadeOut;
    } else if (automatic || key_ == SDL_SCANCODE_PAGEUP || key_ == SDL_SCANCODE_PAGEDOWN) {
        next_ = (page_ + (!automatic && key_ == SDL_SCANCODE_PAGEDOWN ? 15 : 1)) % 16;
        phase_ = Phase::erase;
        restart_text();
    }
    return true;
}

const std::vector<std::uint32_t>& DemoGuide::image() {
    if (dirty_) {
        const auto palette = vortex::palette::generate(vortex::ChannelEncoding::upperSixBits,
            [&](unsigned index, unsigned channel) {
                const auto color = index >= 16 && index < 28 && lighting_.has_colors()
                    ? lighting_.colors()[index-16][channel] : colors_[index][channel];
                return phase_ == Phase::fadeOut ? vortex::channelFade<25,63>(color,0,25-light_)
                                                : vortex::channelFade<25,63>(0,color,light_);
            });
        vortex::IndexedMaterial{indices_.data(),320,240,palette.data()}.write(pixels_.data(),320);
        dirty_ = false;
    }
    return pixels_;
}
}
