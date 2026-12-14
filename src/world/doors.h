#pragma once

#include "resources/instances.h"
#include <vortex/core/geometry/opening_groups.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woe {
// Decode the level's orientation bits and split mode for a fixed cell.
vortex::OpeningCell panel_cell(const PanelInstance& panel);

// Panel indices refer to the unchanged resource list. One Vortex motion per linked group.
class Level;
class LevelDoors {
public:
    LevelDoors() = default;
    explicit LevelDoors(const std::vector<PanelInstance>& panels);
    bool permitted(std::size_t panel) const;
    bool use(std::size_t panel);
    const auto& panels() const { return panels_; }
    const auto& openings() const { return groups_; }
    bool activate_cell(int x, int y);
    bool request_for_actor(EntitySpriteInstance&);
    void maintain_actor_link(EntitySpriteInstance&,bool checkDistance,const Level&);
    void update(std::uint16_t elapsed, int playerX, int playerY);
    std::optional<vortex::OpeningPose> pose(std::size_t panel) const;
    std::optional<unsigned> state(std::size_t panel) const;
    // Positive half displacement in texture coordinates, in texels.
    vortex::Point displacement(std::size_t panel) const;
    std::uint8_t passage(int x, int y, std::uint8_t storedA9) const;

private:
    friend class Level;
    std::vector<PanelInstance> panels_;
    bool start(std::size_t index,vortex::OpeningOrder order);
    bool sample_phase(int playerX,int playerY);
    vortex::OpeningGroups groups_;
    std::vector<std::uint8_t> passageDelta_;
};
}
