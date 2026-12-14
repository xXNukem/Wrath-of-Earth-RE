#pragma once

#include "resources/item_catalog.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace woe {
class Inventory {
public:
    static constexpr unsigned capacity = 10;
    static constexpr std::uint8_t empty = 0xff;
    Inventory() { slots_.fill(empty); }

    const auto& slots() const { return slots_; }
    unsigned selected() const { return selected_; }

    void select(unsigned slot) {
        if (slot >= capacity) throw std::out_of_range("Invalid inventory slot");
        selected_ = slot;
    }
    void next() { selected_ = (selected_ + 1) % capacity; }
    void previous() { selected_ = (selected_ + capacity - 1) % capacity; }

    bool insert(unsigned id) {
        const auto item = checked_item(id);
        const auto slot = std::find(slots_.begin(), slots_.end(), empty);
        if (slot == slots_.end()) return false;
        *slot = item;
        return true;
    }
    unsigned count(unsigned id) const {
        return static_cast<unsigned>(std::count(slots_.begin(), slots_.end(), id));
    }
    void remove(unsigned id, bool all) {
        for (auto& slot : slots_) {
            if (slot != id) continue;
            slot = empty;
            if (!all) break;
        }
    }
    void replace_selected(unsigned id) {
        slots_[selected_] = checked_item(id);
    }
    void clear(unsigned slot) { slots_.at(slot) = empty; }

private:
    static std::uint8_t checked_item(unsigned id) {
        if (id >= ItemCatalog::count) throw std::out_of_range("Invalid inventory item ID");
        return static_cast<std::uint8_t>(id);
    }

    std::array<std::uint8_t, capacity> slots_;
    unsigned selected_{};
};
}
