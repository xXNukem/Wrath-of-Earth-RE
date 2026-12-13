#pragma once
#include "world/projectiles.h"

#include <cstdint>
#include <optional>

namespace woe {
class Level;
class ActorCatalog;
class GameRandom;
struct EntitySpriteInstance;

struct ActorStep {
    CameraPose player;
    std::uint16_t ticks;
    unsigned difficulty;
    bool ecm;
    const ActorCatalog& catalog;
    GameRandom& gameplay;
    GameRandom& heading;
    PlayerHitHandler hitPlayer{};
};

enum class ActorAttack { none, projectileAtPlayer, contactWithPlayer };
struct ActorDecision {
    bool move{};
    ActorAttack attack{};
};

// E899h chooses the next heading or retry delay after a blocked movement.
void blocked_actor(EntitySpriteInstance&, const ActorStep&);
// A live ordinal submits attacks immediately. Detached records expose the decision for DOS probes.
ActorDecision decide_actor(EntitySpriteInstance&, Level&, const ActorStep&, std::optional<unsigned> ordinal = {});
}
