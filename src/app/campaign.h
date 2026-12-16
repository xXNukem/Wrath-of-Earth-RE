#pragma once

#include "app/play_level.h"
#include "app/save_slot.h"

#include <filesystem>
#include <functional>
#include <optional>

namespace woe {
// Stable addresses for session-scoped references and all callbacks.
struct Campaign {
    SaveSlot journal;
    PlaySession session;
    PlayLevel level;

    Campaign(const std::filesystem::path&, unsigned difficulty, unsigned number,
             std::optional<CameraPose>, unsigned threads, int scale, Helmet*,const vortex::world::Trial* trial=nullptr);
    void begin_hud(Helmet&, HudMode, bool female);
    // Cancelling the progress callback discards this candidate.
    bool restore(SaveSlot, const std::function<bool(unsigned)>& progress = {});
    void published(bool retained, bool hand);
};
}
