#include "localization/captions.h"

#include "resources/dos_data.h"
#include "resources/level_data.h"
#include "resources/sound.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace woe::localization {
namespace {
constexpr std::string_view suit[]{
    "Modo de exploración", "Modo de ataque", "Armamento", "Inventario", "Sistemas del traje",
    "Automapa", "Ahorro de energía", "Infrarrojos activados", "¡Atención! Queda poca energía.",
    "¡Atención! Escudo bajo.", "¡Atención! Salud baja.", "¡Nos atacan!",
    "Infrarrojos desactivados", "Queda poca munición."
};

constexpr std::string_view spoken[]{
    "Search mode", "Attack mode", "Weapon systems", "Inventory", "Suit systems", "Automap",
    "Power save", "Infrared active", "Warning! Power low.", "Warning! Shield low.",
    "Warning! Health low.", "Under attack!", "Infrared inactive", "Ammunition low.",
    "Mine entrance locked", "Lift now operative", "Lift inoperative", "Door locked", "Entrance locked",
    "Exhaust vents now closed", "Entrance to transmitter now open", "Exit from transmitter now open",
    "ECM systems drained", "ECM not activated - insufficient battery power", "ECM activated",
    "Multi launcher activated", "Proximity mine primed", "ECM systems destroyed"
};

std::uint16_t number(unsigned id) {
    return sound_key(char('0'+id/10),char('0'+id%10));
}
}

const Text& Captions::get(Language language, std::uint16_t voice, const LevelData& level) {
    static const Text empty;
    if (!voice) return empty;
    if (language_ != language) {
        lines_.clear();
        language_ = language;
    }
    if (lines_.empty()) {
        auto add = [&](std::uint16_t key,Text label) {
            // Reflow manual portrait breaks for the wider subtitle band.
            std::replace(label.begin(),label.end(),std::uint8_t{254},std::uint8_t{253});
            label.erase(std::unique(label.begin(),label.end(),[](auto a,auto b) {
                return a == 253 && b == 253;
            }),label.end());
            lines_.emplace(key,std::move(label));
        };
        if (language == Language::spanish) {
            unsigned i=0;
            for (auto line : suit) add(number(i++),encode(line));
            for (const auto& e : entries()) {
                if (e.voice.size()==2) add(sound_key(e.voice[0],e.voice[1]),encode(e.spanish));
            }
        } else {
            unsigned i=0;
            for (auto line : spoken) add(number(i++),encode(line));
        }
    }
    if (const auto it=lines_.find(voice); it!=lines_.end()) return it->second;
    if (language == Language::english) {
        const auto script = level.script_stream();
        const auto directory = dos_data::word(script,0x16);
        // Only accept records in this level's text area and known SPC pairs.
        for (std::size_t p=directory; directory && p+1<script.size(); p+=2) {
            const auto start = dos_data::word(script,p);
            if (start<24 || start+2>=directory || directory>script.size()) break;
            const auto first=script.begin()+start+2, limit=script.begin()+directory;
            const auto end=std::find(first,limit,255);
            if (end==limit) break;
            Text original(first,end);
            const auto* match=entry(original);
            if (match && match->voice.size()==2 && voice==sound_key(match->voice[0],match->voice[1])) {
                for (auto& c:original) if (c==254 || c==44) c=253;
                return lines_.emplace(voice,std::move(original)).first->second;
            }
        }
    }
    return empty;
}
}
