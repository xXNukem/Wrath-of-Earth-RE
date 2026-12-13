#pragma once
#include "resources/hud_resources.h"
#include <stdexcept>
#include <vortex/core/frame_sequence.h>

namespace woe {
struct HudFace {
    int eyes{},mouth{};
    unsigned blink{};
    template<class NextByte>
    void next(const HudResources& resources,NextByte&& randomByte) {
        for (unsigned tries=0;;++tries) {
            if (tries==1024) throw std::invalid_argument("DOS random cycle contains no mouth frame");
            mouth=randomByte()&7;
            if (mouth!=7) break;
        }
        if (blink || randomByte()<32) blink=vortex::stepLoop(blink,4);
        eyes=blink?resources.blinkFrames[blink]:0;
    }
};
}
