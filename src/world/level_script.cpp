#include "world/level_script.h"
#include <stdexcept>
#include <string>
#include <utility>

namespace woe {
namespace {
std::size_t cell(unsigned x, unsigned y) {
    if (x >= 128 || y >= 128) throw std::out_of_range("Script cell outside level");
    return 128 * y + x;
}
}

LevelScript::LevelScript(const LevelData& level) : code_(level.script_stream()) {
    for (unsigned y = 0; y < 128; ++y)
        for (unsigned x = 0; x < 128; ++x) {
            appearance_[cell(x,y)] = level.attribute(x,y,3);
            passage_[cell(x,y)] = level.attribute(x,y,9);
        }
}

std::uint8_t LevelScript::attribute(unsigned x, unsigned y, unsigned plane) const {
    if (plane == 3) return appearance_[cell(x,y)];
    if (plane == 9) return passage_[cell(x,y)];
    throw std::out_of_range("Expected script plane A3 or A9");
}

class LevelScript::Execution {
public:
    Execution(LevelScript& script, std::optional<WallTarget> wall, std::vector<PanelInstance>& panels)
        : script_(script), wall_(wall), panels_(panels) {}

    ScriptEffects run(ScriptEvent event) {
        pc_ = static_cast<unsigned>(event);
        const auto entry = word();
        if (entry) {
            pc_ = entry;
            block(0);
        }
        undo_.clear();
        return std::move(effects_);
    }

    // An invalid operand or unknown instruction rolls back this event, including linked writes.
    ~Execution() {
        for (auto it = undo_.rbegin(); it != undo_.rend(); ++it) *it->first = it->second;
    }

private:
    LevelScript& script_;
    std::optional<WallTarget> wall_;
    std::vector<PanelInstance>& panels_;
    ScriptEffects effects_;
    std::size_t pc_{};
    unsigned steps_{};
    std::vector<std::pair<std::uint8_t*, std::uint8_t>> undo_;

    unsigned byte() { return script_.code_.at(pc_++); }
    unsigned word() {
        const auto low = byte();
        return low | (byte() << 8);
    }
    void guard(unsigned depth) {
        if (depth > 64 || ++steps_ > 65536) throw std::runtime_error("Level script control-flow limit");
    }
    void write(std::uint8_t& dest, unsigned value) {
        if (dest == std::uint8_t(value)) return;
        undo_.emplace_back(&dest, dest);
        dest = static_cast<std::uint8_t>(value);
    }
    unsigned expr(unsigned depth) {
        guard(depth);
        const auto op = byte();
        switch (op) {
        case 0x00: return byte();
        case 0x10: return word();
        case 0x01: {
            const auto left = expr(depth+1);
            return left == expr(depth+1);
        }
        case 0x02: { // The second offset bypasses the rest of a false conjunction (7FDFh).
            word();
            const auto end = word();
            const auto left = expr(depth+1);
            if (left) return left & expr(depth+1);
            pc_ = end;
            return 0;
        }
        case 0x0b: {
            const auto x = expr(depth+1), y = expr(depth+1), side = expr(depth+1);
            return wall_ && x == unsigned(wall_->x) && y == unsigned(wall_->y) && side == wall_->face;
        }
        case 0x0c: {
            const auto x = expr(depth+1), y = expr(depth+1);
            return script_.appearance_[cell(x,y)];
        }
        case 0x0e: return script_.variables_[expr(depth+1) & 0x3ff];
        default: throw std::runtime_error("Unsupported level script expression " + std::to_string(op));
        }
    }

    void chain(unsigned index, bool enabled, bool setPhase) {
        for (std::size_t n = 0; n < panels_.size(); ++n) {
            auto& r = panels_.at(index).raw;
            auto& a9 = script_.passage_[cell(r[0],r[1])];
            if (setPhase) { // 6C30h, the level 000 use entry targets a stippled panel.
                if ((r[3] & 15) != 6) throw std::runtime_error("Unsupported scripted phase for panel kind");
                write(r[8], enabled ? 0 : 0x20);
                const auto shape = (r[3] & 0x40) ? (r[2] == 1 ? 0x40 : 0x30) : 0x20;
                write(a9, (a9 & 15) | (enabled ? shape : 0));
            } else {
                write(r[3], (r[3] & 0x7f) | (enabled ? 0x80 : 0));
                if ((r[3] & 15) == 8) {
                    const bool diagonal = r[3] & 0x40;
                    const unsigned mask = diagonal ? (r[2]+3) << 4 : 0x20;
                    write(a9, enabled ? a9 | mask : a9 & (diagonal ? 0x0f : 0xdf));
                }
            }
            index = r[6];
            if (index == 0xff) return;
        }
        throw std::runtime_error("Cyclic script panel chain");
    }

    void block(unsigned depth) {
        for (;;) {
            guard(depth);
            const auto op = byte();
            switch (op) {
            case 0x00: { // IF: false branch (FFFF = absent), continuation, expression, true block.
                const auto alternate = word(), next = word();
                if (expr(0)) block(depth+1);
                else if (alternate != 0xffff) { pc_ = alternate; block(depth+1); }
                pc_ = next;
                break;
            }
            case 0x01: { // CASE: continuation, 256 absolute branch offsets, selector expression.
                const auto next = word();
                const auto table = pc_;
                pc_ += 512;
                const auto selector = expr(0) & 255;
                pc_ = table + 2 * selector;
                const auto branch = word();
                if (branch != 0xffff) { pc_ = branch; block(depth+1); }
                pc_ = next;
                break;
            }
            case 0x02: { // 6A23h writes AL to the cell byte and 8000h to its fraction.
                const auto x=expr(0), y=expr(0), heading=expr(0);
                effects_.reposition=CameraPose{((x&255u)<<16)|0x8000,((y&255u)<<16)|0x8000,
                                               static_cast<std::uint16_t>(heading)};
                break;
            }
            case 0x03: {
                const auto x = expr(0), y = expr(0), appearance = expr(0);
                write(script_.appearance_[cell(x,y)], appearance);
                break;
            }
            case 0x04: return;
            case 0x05: // 6AC2h signals a handled use to the caller at 2449h.
                effects_.handledUse = true;
                break;
            case 0x09: // 6C11h evaluates the operand, then replaces AX with current level + 1.
                expr(0);
                effects_.nextLevel = true;
                break;
            case 0x06:
            case 0x0a: {
                const auto index = expr(0), enabled = expr(0);
                chain(index, op == 0x06 ? enabled != 0 : (enabled & 255) != 0, op == 0x0a);
                break;
            }
            case 0x07: {
                const auto index = expr(0), value = expr(0);
                write(script_.variables_[index & 0x3ff], value);
                break;
            }
            case 0x08: {
                const auto index = expr(0), slot = expr(0);
                if (slot >= 256) throw std::runtime_error("Invalid scripted texture slot");
                auto& r = panels_.at(index).raw;
                write(r[4], slot);
                write(r[5], 0);
                break;
            }
            case 0x1a: case 0x20: case 0x21: case 0x22: case 0x23:
            case 0x24: case 0x25: case 0x26:
                hudCommand(static_cast<HudOpcode>(op));
                break;
            case 0x37: expr(0); break; // Audio host.
            case 0x2c: discard(4); break;
            default: throw std::runtime_error("Unsupported level script action " + std::to_string(op));
            }
        }
    }
    void hudCommand(HudOpcode op) {
        HudCommand command{op,{},0,{}};
        const unsigned count = op == HudOpcode::line ? 5 : op == HudOpcode::message ? 3 :
            (op == HudOpcode::redraw || op == HudOpcode::restore) ? 0 : 1;
        for (unsigned i=0; i<count; ++i) command.args[i]=expr(0);
        if (op==HudOpcode::text || op==HudOpcode::message) {
            const auto next=pc_;
            pc_=0x16;
            const auto directory=word();
            pc_=directory+2*command.args[op==HudOpcode::text ? 0 : 2];
            pc_=word();
            command.duration=word();
            for (auto c=byte(); c!=0xff; c=byte()) {
                if ((c>44 || (c==44 && op==HudOpcode::message)) && c<0xfc) throw std::runtime_error("Invalid scenario glyph");
                command.glyphs.push_back(c);
            }
            pc_=next;
        }
        effects_.hud.push_back(std::move(command));
    }
    void discard(unsigned count) {
        while (count--) expr(0);
    }
};

ScriptEffects LevelScript::run(ScriptEvent event, std::optional<WallTarget> target, std::vector<PanelInstance>& panels) {
    return Execution(*this, target, panels).run(event);
}
}
