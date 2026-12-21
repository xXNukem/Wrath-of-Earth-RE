#include "world/level_script.h"
#include "resources/actor_catalog.h"
#include "resources/dos_data.h"
#include "resources/sound.h"
#include "world/level.h"

#include <vortex/core/geometry/opening_groups.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace woe {
namespace {
// Missing game services defer the event. Invalid bytecode remains an error.
struct PendingScriptOperation {};

unsigned hud_operands(HudOpcode op) {
    switch (op) {
    case HudOpcode::redraw:
    case HudOpcode::restore:
    case HudOpcode::whiteFlash:
    case HudOpcode::finale:
        return 0;
    case HudOpcode::movie: return 2;
    case HudOpcode::message: return 3;
    case HudOpcode::line: return 5;
    default: return 1;
    }
}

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
    Execution(LevelScript& script, const UseTargets& targets, CameraPose pose, Level& level,
              std::vector<PanelInstance>& panels, ScenarioState& session, const ScriptItems* items)
        : script_(script), targets_(targets), pose_(pose), level_(level), panels_(panels), session_(session), items_(items) {}

    Interaction preview(ScriptEvent event) {
        evaluate(event,false);
        if (event==ScriptEvent::pickupHint)
            return pickupAvailable_ ? Interaction::pickup : Interaction::none;
        if (event==ScriptEvent::object)
            return effects_.hud.empty() ? Interaction::none : Interaction::talk;
        // Level 006 recomputes a puzzle even on an empty use. A write alone
        // does not imply a target. Conversely, 009 at +34FA has no 05h.
        if (!matchedTarget_) return Interaction::none;
        if (effects_.nextLevel || effects_.reposition) return Interaction::use;
        if (effects_.handledUse || !undo_.empty() || slots_ || patches_) return Interaction::activate;
        return effects_.hud.empty() ? Interaction::none : Interaction::use;
    }

    void evaluate(ScriptEvent event, bool environmentSample) {
        if (environmentSample) {
            // 1AF2h precedes SI=0. Keep counters in the same undo log.
            for (unsigned index=256;index<509;++index) {
                auto& remaining=session_.variables[index];
                if (remaining) write(remaining,remaining-1);
            }
        }
        pc_ = static_cast<unsigned>(event);
        const auto entry = word();
        if (entry) {
            pc_ = entry;
            block(0);
        }
        if (!environmentSample && !effects_.playerDamage.empty()) throw PendingScriptOperation{};
    }

    ScriptEffects run(ScriptEvent event, bool environmentSample) {
        evaluate(event,environmentSample);
        if (shots_) level_.projectiles=std::move(*shots_);
        if (patches_) script_.patches_=std::move(*patches_);
        if (patches_) ++level_.geometryRevision_;
        if (materialChanged_) ++level_.materialRevision_;
        if (lightChanged_) {
            ++level_.ambientRevision_;
            level_.projectileLight_.clear();
        }
        if (slots_) items_->inventory.get() = *slots_;
        for (const auto& [index, occupant] : occupancyWrites_) level_.occupants_[index] = occupant;
        undo_.clear();
        return std::move(effects_);
    }

    // An invalid operand or unknown instruction rolls back this event, including linked writes.
    ~Execution() {
        for (auto it = undo_.rbegin(); it != undo_.rend(); ++it) *it->first = it->second;
    }

private:
    LevelScript& script_;
    const UseTargets& targets_;
    CameraPose pose_;
    Level& level_;
    std::vector<PanelInstance>& panels_;
    ScenarioState& session_;
    const ScriptItems* items_;
    std::optional<Inventory> slots_; // Publish slot edits only when the whole event succeeds.
    std::optional<Projectiles> shots_;
    std::optional<std::vector<TexturePatch>> patches_;
    bool lightChanged_{}, materialChanged_{};
    void material(std::uint8_t& dest, unsigned value) {
        if (dest != std::uint8_t(value)) materialChanged_ = true;
        write(dest, value);
    }
    bool matchedTarget_{}, pickupAvailable_{};
    ScriptEffects effects_;
    std::size_t pc_{};
    unsigned steps_{};
    std::vector<std::pair<std::uint8_t*, std::uint8_t>> undo_;

    // 19h changes occupancy in instruction order only after the whole event succeeds.
    std::vector<std::pair<std::size_t,int>> occupancyWrites_;

    void relocate_actor(unsigned ordinal,unsigned x,unsigned y) {
        auto& actor=level_.script_instances().entities.at(ordinal);
        const auto oldCell=cell(actor.cell_x(),actor.cell_y());
        const auto newCell=cell(x,y);
        occupancyWrites_.emplace_back(oldCell,-1);
        occupancyWrites_.emplace_back(newCell,static_cast<int>(ordinal));
        // 75D3h writes the fractional word and cell byte of each coordinate.
        write(actor.raw[0],0); write(actor.raw[1],0x80); write(actor.raw[2],x);
        write(actor.raw[4],0); write(actor.raw[5],0x80); write(actor.raw[6],y);
    }

    Inventory& edit_slots() {
        if (!items_) throw PendingScriptOperation{};
        if (!slots_) slots_=items_->inventory.get();
        return *slots_;
    }
    void grant(unsigned id) {
        if (!edit_slots().insert(id)) throw PendingScriptOperation{};
        effects_.hud.push_back({HudOpcode::message,{},0x300,items_->catalog.get().pickup_text(id)});
    }
    unsigned byte() { return script_.code_.at(pc_++); }
    unsigned word() {
        const auto value = dos_data::word(script_.code_, pc_);
        pc_ += 2;
        return value;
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
        case 0x02: case 0x03: { // Short-circuit AND / OR use an absolute continuation.
            word();
            const auto end = word();
            const auto left = expr(depth+1);
            if (op==0x02 && left) return left & expr(depth+1);
            if (op==0x03 && !left) return left | expr(depth+1);
            pc_ = end;
            return left;
        }
        case 0x04: case 0x05: case 0x06: case 0x07: case 0x08: case 0x09: {
            const unsigned left=expr(depth+1), right=expr(depth+1);
            switch (op) {
            case 4: return left & right;
            case 5: return left | right;
            case 6: return left ^ right;
            case 7: return left != right;
            case 8: return std::uint16_t(left+right);
            default: return std::uint16_t(left-right);
            }
        }
        case 0x0a: {
            const auto x=expr(depth+1), y=expr(depth+1);
            return (pose_.x>>16)==(x&255) && (pose_.y>>16)==(y&255);
        }
        case 0x0b: {
            const auto x = expr(depth+1), y = expr(depth+1), side = expr(depth+1);
            const auto& wall=targets_.wall;
            const bool hit=wall && (x&255)==unsigned(wall->x) && (y&255)==unsigned(wall->y) &&
                           (side&255)==wall->face;
            matchedTarget_ |= hit;
            return hit;
        }
        case 0x0c: {
            const auto x = expr(depth+1), y = expr(depth+1);
            return script_.appearance_[cell(x,y)];
        }
        case 0x0d: return targets_.eventId;
        case 0x0e: return session_.variables[expr(depth+1) & 0x3ff];
        case 0x0f: {
            const auto x1=expr(depth+1), y1=expr(depth+1), x2=expr(depth+1), y2=expr(depth+1);
            const auto x=pose_.x>>16, y=pose_.y>>16;
            return x>=(std::min(x1,x2)&255) && x<=(std::max(x1,x2)&255) &&
                   y>=(std::min(y1,y2)&255) && y<=(std::max(y1,y2)&255);
        }
        case 0x11: case 0x12:
            if (!targets_.projectileCell) throw PendingScriptOperation{};
            return (*targets_.projectileCell)[op-0x11];
        case 0x13: return pose_.x>>16;
        case 0x14: return pose_.y>>16;
        case 0x15: case 0x1b: {
            const auto x=expr(depth+1), y=expr(depth+1);
            return level_.attribute(x,y,op==0x15 ? 0 : 2);
        }
        case 0x16: {
            const auto id=expr(depth+1)&255;
            if (!items_) throw PendingScriptOperation{};
            return (slots_ ? *slots_ : items_->inventory.get()).count(id);
        }
        case 0x17: case 0x1a: {
            const auto index=expr(depth+1);
            const auto& hits=op==0x17 ? targets_.centeredPanels : targets_.centeredCells;
            const bool hit=std::find(hits.begin(),hits.end(),index)!=hits.end();
            matchedTarget_ |= hit;
            return hit ? 0xffff : 0;
        }
        case 0x18: {
            const auto x=expr(depth+1), y=expr(depth+1);
            for (const auto& panel:panels_)
                if (panel.raw[0]==x && panel.raw[1]==y) return panel.slot();
            return 0;
        }
        case 0x1c: return level_.actor(expr(depth+1)).state()==5 ? 0xffff : 0;
        case 0x19: return panels_.at(expr(depth+1)).slot();
        default:
            if (op<=0x1d) throw PendingScriptOperation{};
            throw std::runtime_error("Invalid level script expression " + std::to_string(op));
        }
    }

    void chain(unsigned index, bool enabled, bool setPhase) {
        const auto status=vortex::visitOpeningChain(panels_.size(),index,[&](auto id,auto) {
            auto& r = panels_[id].raw;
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
                    // 6B40h masks the live byte. In 00A several heads can
                    // already have displaced the attached panel's A9.
                    const auto delta = level_.doors.passage(r[0],r[1],0);
                    const auto live = std::uint8_t(a9 + delta);
                    const auto value = enabled ? live | mask : live & (diagonal ? 0x0f : 0xdf);
                    write(a9,std::uint8_t(value - delta));
                }
            }
            return panels_[id].next();
        });
        if (status==vortex::OpeningChainStatus::outOfBounds)
            throw std::out_of_range("Script panel outside level");
        if (status==vortex::OpeningChainStatus::cycle)
            throw std::runtime_error("Cyclic script panel chain");
    }

    void patch_texture() {
        // Three independent digit windows in 003. Keep only the last committed
        // digit per window. Renderer contexts reconstruct the visible texture.
        const TexturePatch patch{expr(0),expr(0),expr(0),expr(0),expr(0)};
        if (patch.x>48 || patch.y>48 || patch.digit>=10 ||
            !level_.library_offset(patch.destination) || !level_.library_offset(patch.source))
            throw std::out_of_range("Script texture digit outside page");
        if (!patches_) patches_=script_.patches_;
        const auto match=std::find_if(patches_->begin(),patches_->end(),[&](const auto& item) {
            return item.destination==patch.destination && item.x==patch.x && item.y==patch.y;
        });
        if (match==patches_->end()) patches_->push_back(patch);
        else *match=patch;
    }

    void launch() {
        const auto heading=expr(0), x=expr(0), y=expr(0), selector=expr(0)&63;
        if (!level_.actorCatalog_) throw PendingScriptOperation{};
        if (x>=128 || y>=128) throw std::out_of_range("Script projectile outside level");
        const CameraPose source{(x<<16)+0x8000,(y<<16)+0x8000,std::uint16_t(heading)};
        if (!shots_) shots_=level_.projectiles;
        if (!shots_->fire_scripted(source,level_.actorCatalog_->projectile(selector))) return;
        if (const auto cue=level_.positional(Sound::gun(selector),x,y,pose_))
            effects_.hud.push_back({HudOpcode::effect,{cue->key,cue->tag}});
    }

    void set_light(unsigned x,unsigned y,unsigned value) {
        auto& light=level_.attribute_byte(x,y,0);
        if (light!=value) lightChanged_=true;
        write(light,value);
    }

    void rectangle(unsigned op) {
        const auto x1=expr(0),y1=expr(0),x2=expr(0),y2=expr(0),value=expr(0);
        if (std::max({x1,y1,x2,y2})>=128) throw std::out_of_range("Script map rectangle");
        const auto [left, right] = std::minmax(x1, x2);
        const auto [top, bottom] = std::minmax(y1, y2);
        for (auto y = top; y <= bottom; ++y) {
            for (auto x = left; x <= right; ++x) {
                if (op==0x2f) material(script_.appearance_[cell(x,y)],value);
                else if (op==0x10) set_light(x,y,value);
                else if (op == 0x0e)
                    material(level_.attribute_byte(x, y, 1), value);
                else {
                    auto& terrain=level_.attribute_byte(x,y,5);
                    write(terrain,(terrain&15)|(value<<4));
                }
            }
        }
    }

    void conditional(unsigned depth) {
        const auto alternate = word();
        const auto next = word();
        if (expr(0)) {
            block(depth + 1);
        } else if (alternate != 0xffff) {
            pc_ = alternate;
            block(depth + 1);
        }
        pc_ = next;
    }

    void select_branch(unsigned depth) {
        const auto next = word();
        const auto table = pc_;
        pc_ += 256 * 2; // The selector expression follows the absolute branch offsets.
        const auto selector = expr(0) & 255;
        const auto branch = dos_data::word(script_.code_, table + 2 * selector);
        if (branch != 0xffff) {
            pc_ = branch;
            block(depth + 1);
        }
        pc_ = next;
    }

    void relocate_player(bool read_heading) {
        const auto x = expr(0);
        const auto y = expr(0);
        // 751Eh keeps the heading on a two-coordinate relocation.
        const auto heading = read_heading ? expr(0) : pose_.heading;
        pose_ = {((x & 255u) << 16) | 0x8000, ((y & 255u) << 16) | 0x8000,
                 static_cast<std::uint16_t>(heading)};
        effects_.reposition = pose_;
    }

    void relocate_object(bool ground) {
        const auto index = expr(0);
        const auto x = expr(0);
        const auto y = expr(0);
        auto& list = level_.script_instances();
        if (ground) {
            // A previous pickup can shorten the original indexed ground list.
            if (index >= list.ground.size()) return;
            auto& record = list.ground[index].raw;
            write(record[1], x);
            write(record[2], y);
        } else {
            auto& record = list.cells.at(index).raw;
            material(record[0], x);
            material(record[1], y);
        }
    }

    void block(unsigned depth) {
        for (;;) {
            guard(depth);
            const auto op = byte();
            switch (op) {
            case 0x00: conditional(depth); break;
            case 0x01: select_branch(depth); break;
            case 0x02: case 0x18: relocate_player(op == 0x02); break;
            case 0x03: case 0x30: {
                const auto x = expr(0), y = expr(0), appearance = expr(0);
                material(script_.appearance_[cell(x,y)], appearance);
                break;
            }
            case 0x04: return;
            case 0x05: // 6AC2h signals a handled use to the caller at 2449h.
                effects_.handledUse = true;
                effects_.hud.push_back({HudOpcode::useHand});
                break;
            case 0x09: // 6C11h evaluates the operand, then replaces AX with current level + 1.
                expr(0);
                if (level_.number()+1 >= LevelData::level_count)
                    throw std::out_of_range("Level script requested a successor beyond the campaign");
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
                write(session_.variables[index & 0x3ff], value);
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
            case 0x29: case 0x2a: case 0x2b: case 0x38:
                hud_command(static_cast<HudOpcode>(op));
                break;
            case 0x0b: {
                const auto x=expr(0),y=expr(0),value=expr(0);
                material(level_.attribute_byte(x, y, 1), value);
                break;
            }
            case 0x0c: case 0x13: {
                const auto x=expr(0),y=expr(0),value=expr(0);
                auto& terrain=level_.attribute_byte(x,y,5);
                write(terrain,op==0x0c ? (terrain&0xf0)|(value&15) : (terrain&15)|(value<<4));
                break;
            }
            case 0x0d: {
                const auto x=expr(0),y=expr(0),value=expr(0);
                set_light(x,y,value);
                break;
            }
            case 0x0e: case 0x10: case 0x14: case 0x2f: rectangle(op); break;
            case 0x15: { // The sixth operand indexes the same scenario text directory as 26h.
                discard(5);
                const auto text=expr(0);
                HudCommand speech{HudOpcode::conversation, {expr(0)}};
                read_text(speech,text);
                effects_.hud.push_back(std::move(speech));
                break;
            }
            case 0x16: {
                const auto index=expr(0),enabled=expr(0);
                auto& flags=level_.script_instances().entities.at(index).raw[16];
                write(flags,(flags&0x7f)|(enabled?0x80:0));
                break;
            }
            case 0x17: case 0x2d: relocate_object(op == 0x2d); break;
            case 0x19: {
                const auto ordinal=expr(0), x=expr(0), y=expr(0);
                relocate_actor(ordinal,x&255,y&255);
                break;
            }
            case 0x1b: {
                auto& carried=level_.script_instances().entities.at(expr(0)).raw[19];
                if (carried!=Inventory::empty) {
                    grant(carried&0x7f);
                    write(carried,Inventory::empty);
                }
                break;
            }
            case 0x1e: patch_texture(); break;
            case 0x1f: launch(); break;
            case 0x1c: grant(expr(0)&0x7f); break;
            case 0x28: write(session_.showCountdown,1); break;
            case 0x2e:
                write(session_.pickupHint,expr(0));
                pickupAvailable_=session_.pickupHint!=0;
                break;
            case 0x31: {
                const auto index=expr(0),base=expr(0);
                auto& record=level_.script_instances().cells.at(index).raw;
                material(record[4],base);
                material(record[5],base>>8);
                break;
            }
            case 0x34: {
                const auto index=expr(0);
                if (!level_.actorCatalog_) throw PendingScriptOperation{};
                if (index>=ProjectileCatalog{}.size()) throw std::out_of_range("Invalid script damage");
                effects_.playerDamage.push_back(level_.actorCatalog_->projectile(index).power);
                break;
            }
            case 0x32: {
                const auto id=expr(0),enabled=expr(0);
                const auto& r=level_.instances().cells.at(id).raw;
                auto& passage=script_.passage_[cell(r[0],r[1])];
                write(passage,(passage&15)|(enabled?16:0));
                break;
            }
            case 0x35: {
                const auto appearance=expr(0),side=expr(0)&3,value=expr(0);
                material(level_.face_material_byte(appearance,side,0),value);
                material(level_.face_material_byte(appearance,side,1),value>>8);
                break;
            }
            case 0x36: {
                auto& slots=edit_slots();
                slots.clear(slots.selected());
                break;
            }
            case 0x1d: case 0x27: {
                const auto id=expr(0)&255;
                if (items_) edit_slots().remove(id,op==0x27);
                break;
            }
            case 0x37: hud_command(HudOpcode::speech); break;
            case 0x2c: {
                const auto x = expr(0), y = expr(0);
                const Sound sound{std::uint16_t(expr(0)), std::uint8_t(expr(0))};
                // Sample A9 here. Publish only after the event commits.
                if (const auto cue = level_.positional(sound, x, y, pose_))
                    effects_.hud.push_back({HudOpcode::effect, {cue->key, cue->tag}});
                break;
            }
            default:
                if (op<=0x38) throw PendingScriptOperation{};
                throw std::runtime_error("Invalid level script action " + std::to_string(op));
            }
        }
    }

    void hud_command(HudOpcode op) {
        HudCommand command{op};
        const auto count = hud_operands(op);
        for (unsigned i = 0; i < count; ++i) command.args[i] = expr(0);
        if (op == HudOpcode::text) read_text(command, command.args[0]);
        if (op == HudOpcode::message) read_text(command, command.args[2]);
        effects_.hud.push_back(std::move(command));
    }

    void read_text(HudCommand& command, unsigned index) const {
        // Text uses an independent cursor. The next instruction is already at pc_.
        const auto& code = script_.code_;
        const auto directory = dos_data::word(code, 0x16);
        std::size_t pos = dos_data::word(code, directory + 2 * index);
        command.duration = dos_data::word(code, pos);
        pos += 2;
        for (auto c = code.at(pos++); c != 0xff; c = code.at(pos++)) {
            const bool extraGlyph = c == 44 && command.op != HudOpcode::message;
            if (!extraGlyph && !dos_data::text_code(c)) throw std::runtime_error("Invalid scenario glyph");
            command.glyphs.push_back(c);
        }
    }

    void discard(unsigned count) {
        while (count--) expr(0);
    }
};

Interaction LevelScript::preview(ScriptEvent event,const UseTargets& targets,CameraPose pose,
                                 Level& level,std::vector<PanelInstance>& panels,ScenarioState& session,
                                 const ScriptItems* items) {
    try {
        return Execution(*this,targets,pose,level,panels,session,items).preview(event);
    } catch (const PendingScriptOperation&) {
        return Interaction::none;
    }
}

ScriptEffects LevelScript::run(ScriptEvent event, const UseTargets& targets, CameraPose pose,
                               Level& level, std::vector<PanelInstance>& panels, ScenarioState& session,
                               const ScriptItems* items, bool environmentSample) {
    try {
        return Execution(*this,targets,pose,level,panels,session,items).run(event,environmentSample);
    } catch (const PendingScriptOperation&) {
        return {};
    }
}
}
