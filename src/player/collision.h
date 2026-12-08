#pragma once

namespace woe {
class Level;
struct CameraPose;

// Commit one axial displacement if the swept footprint and destination are clear.
void move_player_axis(const Level& level, CameraPose& pose, bool alongY, int delta);
}
