#pragma once

#include <array>
#include <atomic>

namespace woe {
// Frame visibility written by column workers and read after ray traversal joins.
using VisitedCells = std::array<std::atomic_bool, 128 * 128>;
}
