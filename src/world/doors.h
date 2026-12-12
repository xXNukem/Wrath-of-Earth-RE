#pragma once

#include "resources/instances.h"
#include <vortex/core/geometry/opening_groups.h>
#include <optional>

namespace woe {
// Panel indices refer to the unchanged resource list. One Vortex motion per linked group.
class Level;
class LevelDoors {
public:
    LevelDoors() = default;
    explicit LevelDoors(const std::vector<PanelInstance>& panels);
    bool use(std::size_t panel);
    const auto& panels() const { return panels_; }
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
    using Group=vortex::OpeningGroup;
    std::optional<std::size_t> at_cell(int x,int y) const;
    void start(Group&);
    bool sample_phase(int playerX,int playerY);
    vortex::OpeningGroups groups_;
    std::vector<std::uint8_t> passageDelta_;
    std::uint8_t ticks_{};
};
}
