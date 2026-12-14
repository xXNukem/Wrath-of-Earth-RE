#include "render/hud_instruments.h"
#include "geometry/viewport.h"
#include "localization/art.h"
#include "localization/catalog.h"
#include "localization/font.h"
#include "player/inventory.h"
#include "render/first_person_weapon.h"
#include "render/hud_canvas.h"
#include "world/level.h"

#include <vortex/core/graphics/frame_operations.h>
#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/graphics/indexed_blit.h>
#include <vortex/core/graphics/integer_line.h>
#include <vortex/core/math/fixed_point.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace woe {
namespace {
using Rect=vortex::IndexedRect;
using Bytes=std::vector<std::uint8_t>;

using Canvas=HudCanvas;

std::string shortcut(const HudResources& hud, const HudShortcuts& hints, HudShortcuts::Key key) {
    auto name = localization::ui(hud.language, hints.names[key]);
    if (name == "=" || name == "+") return localization::ui(hud.language, "Plus");
    if (name == "-") return localization::ui(hud.language, "Minus");
    std::string_view remaining(name);
    while (!remaining.empty()) {
        std::size_t length;
        if (localization::letter(remaining, length) >= 254)
            return localization::ui(hud.language, "Key") + " " + std::to_string(hints.codes[key]);
        remaining.remove_prefix(length);
    }
    return name;
}

bool legend(Canvas canvas, const HudResources& hud, const HudShortcuts& hints, HudShortcuts::Key key,
            const char* original, const char* verb, const HudResources::Panel& panel, int y) {
    if (hints.names[key].empty() ||
        (!hints.modern && hud.language == Language::english && hints.names[key] == original)) return false;
    const auto box = Canvas::panelBounds(panel);
    const auto prefix = localization::encode(shortcut(hud, hints, key));
    const auto label = localization::encode(localization::ui(hud.language, verb));
    const int width = localization::hud_run(hud, prefix).width();
    const int end = box.x + box.width - 3;
    const int x = std::max(box.x + 3, box.x + (box.width - width - 3 - localization::hud_run(hud,label).width())/2);
    const int split = x + std::min(width, (end - x)/2);
    canvas.text(hud, prefix, x, y, 0x3d, split, true);
    canvas.text(hud, label, split + 3, y, 0x31, end, true);
    return true;
}

void write_digits(Bytes& label, std::size_t start, unsigned value, unsigned digits) {
    vortex::visitDigits(value, digits, [&](unsigned i, unsigned digit) {
        label.at(start + i) = static_cast<std::uint8_t>(26 + digit);
    });
}

Bytes decimal(Bytes label, unsigned value, unsigned digits) {
    if (label.size() < digits) throw std::logic_error("Invalid numeric HUD template");
    write_digits(label, label.size() - digits, value, digits);
    return label;
}
}

template<class Draw,class Signature>
void HudInstruments::set(Slot slot,Rect box,int key,const Signature& signature,Draw draw) {
    auto destination=box;
    destination.x+=inset();
    if (slot==mode) destination.x=0;
    if (slot==portrait) destination.x=frameColumn(box.x+box.width/2)-box.width/2;
    if (slot==cursor) destination.x=cursorColumn(box.x+7,box.y+7)-7;
    layers_.set(slot,destination,key,signature,[&](auto& pixels){draw(Canvas{box,pixels});});
}

void HudInstruments::hide(Slot slot) {
    layers_.hide(slot);
}

void HudInstruments::invalidate_text() {
    // Preserve portrait timing, panel state and their random streams.
    for (int slot=mode; slot<portrait; ++slot) hide(Slot(slot));
    lastMessage_.clear();
}

void HudInstruments::reset() {
    // Keep the configured helmet overlay across level changes.
    for (int slot=mode;slot<count;++slot) hide(Slot(slot));
    layers_.setPieces(WeaponPieces{});
    clock_={true,0};
    standalone_={};
    speaker_.reset();
    portraitInterval_={};
    legend_.reset();
    lastMessage_.clear();
}

void HudInstruments::drawMap(const HudResources& h,const Level& level,CameraPose pose,
                             const HudReadouts& state,bool blink) {
    const bool large=state.mode==HudMode::automap;
    const auto& panel=h.panels[large?4:1];
    auto bounds=Canvas::panelBounds(panel);
    bounds.x+=inset();
    const Rect annotations{bounds.x,bounds.y,bounds.width+8,bounds.height+4};
    const auto revision=state.exploredCell ? state.explorationRevision : level.exploration_revision();
    const vortex::GridMapLayers patches{{map,bounds},{marks,annotations},
        {places,large?Rect{96+inset(),28,212,142}:Rect{}},marker,0,
        blink?std::nullopt:std::optional{std::uint8_t(state.alternateMarker?15:14)}};
    (large?fullMap:insetMap).compose(layers_,patches,{bounds.x+1,bounds.y+1},
        {int(pose.x>>16),int(pose.y>>16)},large?state.mapOrigin:std::nullopt,revision,state.mapMarks,
        [&](Canvas c){Canvas{Canvas::panelBounds(panel),c.pixels}.panel(panel);},
        [&](int x,int y) {
            const auto cell=state.exploredCell ? state.exploredCell(x,y) : level.attribute(x,y,6);
            const int kind=(cell&14)>>1;
            return vortex::MapTile{std::uint8_t(kind==0?10:kind==1?5:3),kind<2};
        },[&](Canvas c,std::size_t n,Rect p) {
            c.fill(p.x,p.y,p.width,p.height,13);
            c.text(h,{std::uint8_t(n)},p.x+p.width+2,p.y,0x3d);
        },[&](Canvas c,const auto& project) {
            if (!legend_) legend_=level.map_legend();
            const int right = 304+inset();
            c.text(h,legend_->title,96+inset(),28,0x3d,right);
            std::vector<Rect> used;
            for (const auto& place:legend_->places) if (const auto p=project({int(place.x),int(place.y)})) {
                c.fill(p->x,p->y,p->width,p->height,13);
                int x = p->x+4, y = p->y;
                if (h.language != Language::english) {
                    const int width = Canvas::textRun(h,place.name).width();
                    const int left = bounds.x+1, end = bounds.x+bounds.width-1;
                    if (x+width>end) x = std::max(left,p->x-width-1);
                    x = std::clamp(x,left,std::max(left,end-width));
                    // Prefer the side of the marker, then the closest free
                    // baseline within the map. Leave room for diacritics.
                    const int first = bounds.y+3, last = bounds.y+bounds.height-6;
                    y = std::clamp(y,first,last);
                    for (int step=0; step<bounds.height; ++step) {
                        const int candidate = y + (step%2 ? -1 : 1)*((step+1)/2)*8;
                        if (candidate<first || candidate>last) continue;
                        const Rect box{x,candidate-2,width,7};
                        if (std::any_of(used.begin(),used.end(),[&](Rect prior) {
                            const auto overlap = vortex::intersectIndexed(box,prior);
                            return overlap.width>0 && overlap.height>0;
                        })) continue;
                        used.push_back(box);
                        y = candidate;
                        break;
                    }
                }
                c.text(h,place.name,x,y,0x3d,right);
            }
        });
}

void HudInstruments::drawTransitions(const HudResources& h,const HudPanelPlayback& panels) {
    constexpr int panelIds[]={1,4,5,6,9,10,11,12,13,14,15,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,52,53,54,61};
    for (auto id:panelIds) {
        const auto phase=panels.shown(id)?panels.phase(id):7;
        const auto slot=Slot(transition+id);
        if (!phase || phase>=7) {hide(slot); continue;}
        auto p=h.panels[id];
        p.halfHeight>>=h.panelShift.at(phase);
        p.shaded=true;
        set(slot,Canvas::panelBounds(p),0,{int(phase)},[&](Canvas c){c.panel(p);});
    }
}

void HudInstruments::drawGauges(const HudResources& h,const HudReadouts& state,bool blink) {
    for (unsigned i=0;i<6;++i) {
        const auto slot=Slot(gauge0+i);
        const int height=panels(state).height(i);
        if (!height) {hide(slot);continue;}
        int color=h.gauge_colors[height>>3];
        if (state.controller()!=InstrumentStatus::offline && i==1) color=h.cell_high_colors[height>>1];
        if (state.controller()!=InstrumentStatus::offline && i==2) color=h.cell_low_colors[height>>3];
        if (color==14 && !blink) color=255;
        const int left=frameColumn(h.gauge_x[i]);
        const int width=frameColumn(h.gauge_x[i]+4)-left;
        const Rect fill{left,h.gauge_bottom-height+1,width,height};
        layers_.set(slot,fill,0,std::array<int,1>{color},[&](Bytes& pixels){
            std::fill(pixels.begin(),pixels.end(),std::uint8_t(color));
        });
    }
}

void HudInstruments::drawSearch(const HudResources& h,CameraPose pose,unsigned stridePhase,const HudReadouts& state) {
    const auto& active=panels(state);
    const int heading=((pose.heading>>5)+active.drift())&127;
    const int w=h.compass_columns,rows=int(h.compass.front().size());
    if (!active.open(2)) hide(compass);
    else set(compass,{h.compass_right-w+1,h.compass_bottom-rows+1,w,rows},0,{heading},[&](Canvas c){
        vortex::IndexedTransform strip;
        strip.flipX=strip.flipY=strip.columnMajor=strip.wrapX=true;
        auto compassBank = h.compass;
        if (h.language == Language::spanish) {
            // N_SETUP.DRV 5CDBh. Replace only W with O, keeping the
            // six-row shaded compass alphabet and the tick marks below.
            constexpr std::uint8_t west[5][6]{
                {0,3,1,1,1,0},{3,0,0,0,0,1},{3,0,0,0,0,1},{3,0,0,0,0,1},{0,3,1,1,1,0}};
            for (unsigned x=0;x<5;++x) std::copy_n(west[x],6,compassBank[62+x].begin()+6);
        }
        if (!vortex::blitIndexed(compassBank,{heading-w/2,0,w,rows},c.pixels.data(),w,rows,w,
                                 {0,0,w,rows},-1,strip))
            throw std::logic_error("Invalid HUD compass");
    });
    const int phase=(stridePhase>>14)&3;
    if (!active.open(3) || state.controller()!=InstrumentStatus::healthy) hide(stride);
    else set(stride,{130,80,61,21},0,{phase},[&](Canvas c){
        c.line(132,80,132,100,3);
        c.line(188,80,188,100,3);
        for (int y=0;y<21;++y) if (((phase+y)&3)==0) {
            c.line(130,80+y,131,80+y,3);
            c.line(189,80+y,190,80+y,3);
        }
    });
    const auto t=state.contact;
    if (active.open(8) && state.radar()!=InstrumentStatus::offline && t)
        drawContact(contact,h,*t,state.sceneRowOffset,state.radar()==InstrumentStatus::healthy);
    else hide(contact);
}

int HudInstruments::project(int column) const {
    constexpr int middle=scene_width/2;
    return middle+int(std::lround((column-middle)*magnification_));
}

void HudInstruments::drawContact(Slot slot,const HudResources& h,HudContact t,int offset,bool identify) {
    const int k = int(std::lround(t.halfSize*magnification_));
    t.center=project(t.center);
    // The highest label starts at 83-k. The lower edge ends at 90+k.
    if (k <= 2 || k > 81 || unsigned(t.center) >= scene_width ||
        offset < -(90 + k) || offset >= HudScreen::height - (83 - k)) {
        hide(slot);
        return;
    }
    const int x = t.center + HudResources::visor_x;
    const int left = std::max(x - k, 16), right = std::min(x + k, 304);
    const int top = std::max(0, 83 - k + offset);
    set(slot,{left,top,std::min(320,std::max(right+1,left+45))-left,91+k+offset-top},0,
        {x,k,t.friendly,identify},[&](Canvas c){
        c.line(left,89-k+offset,right,89-k+offset,5);
        c.line(left,90+k+offset,right,90+k+offset,5);
        for (int side:{x-k,x+k}) if (side>=16 && side<=304)
            c.line(side,89-k+offset,side,90+k+offset,5);
        if (k+7<82 && identify) c.text(h,t.friendly?h.friendlyLabel:h.hostileLabel,left,83-k+offset);
    });
}

void HudInstruments::drawAutomap(const HudResources& h,CameraPose pose,ColumnRay direction,const HudReadouts& state) {
    const auto& active=panels(state);
    auto number=[&](Slot slot,unsigned panel,int y,unsigned value,const Bytes& label){
        if (!active.open(panel)) {hide(slot);return;}
        set(slot,Canvas::panelBounds(h.panels[panel]),0,{int(value)},[&](Canvas c){
            c.panel(h.panels[panel]); c.text(h,decimal(label,value,4),44,y);
        });
    };
    number(coordinateX,5,39,pose.x>>10,h.xLabel);
    number(coordinateY,6,53,pose.y>>10,h.yLabel);
    const auto offset=vortex::math::scaleDirection16(20,direction.dx,direction.dy);
    const int sin=int(offset.y),cos=int(offset.x);
    if (!active.open(7)) hide(needle);
    else set(needle,{236,68,50,62},254,{sin,cos,int(state.controller())},[&](Canvas c){
        c.piece(h.bank.pieces[4],241,68);
        if (state.controller() == InstrumentStatus::healthy) {
            // scaleDirection16 bounds both components by the 20-pixel needle length.
            const int tailX = static_cast<int>(vortex::math::fixedFloor<2>(-cos));
            const int tailY = static_cast<int>(vortex::math::fixedFloor<2>(sin));
            c.line(260 + cos, 100 - sin, 260 + tailX, 100 + tailY, 2, vortex::VerticalEndpoint::ExcludeBottom);
        }
    });
    struct Arrow { unsigned panel, piece; int x, y; };
    constexpr Arrow arrows[] = {{9, 24, 36, 128}, {10, 25, 56, 128}, {11, 26, 76, 128},
                                {12, 23, 56, 107}, {13, 27, 56, 148}};
    struct Command { unsigned panel; int line, textX; };
    constexpr Command commands[] = {{14, 95, 56}, {15, 81, 57}, {54, 67, 56}};
    int mask = 0;
    for (unsigned i = 0; i < std::size(arrows); ++i) {
        if (active.open(arrows[i].panel)) mask |= 1 << i;
    }
    for (unsigned i = 0; i < std::size(commands); ++i) {
        if (active.open(commands[i].panel)) mask |= 1 << (std::size(arrows) + i);
    }
    using Keys = HudShortcuts;
    const auto& hints = state.shortcuts;
    const auto& keys = hints.codes;
    set(mapButtons, {31, 63, 63, 103}, 254,
        {mask, keys[Keys::clearMarks], keys[Keys::mark], keys[Keys::scan], hints.modern}, [&](Canvas canvas) {
        for (unsigned i = 0; i < std::size(arrows); ++i) {
            if (!(mask & (1 << i))) continue;
            const auto& arrow = arrows[i];
            canvas.panel(h.panels[arrow.panel]);
            canvas.piece(h.bank.pieces[arrow.piece], arrow.x, arrow.y);
        }
        for (unsigned i = 0; i < std::size(commands); ++i) {
            if (!(mask & (1 << (std::size(arrows) + i)))) continue;
            const auto& command = commands[i];
            canvas.panel(h.panels[command.panel]);
            constexpr Keys::Key actions[]{Keys::clearMarks, Keys::mark, Keys::scan};
            constexpr const char* originals[]{"C","M","S"};
            constexpr const char* verbs[]{"Clear","Mark","Scan"};
            if (legend(canvas, h, hints, actions[i], originals[i], verbs[i], h.panels[command.panel], command.line))
                continue;
            canvas.text(h, h.mapCommands[2 * i], 52, command.line, 0x3d);
            canvas.text(h, h.mapCommands[2 * i + 1], command.textX, command.line);
        }
    });
    if (!active.open(61)) {hide(radius);return;}
    const int value=state.sonar?state.sonar->radius():-1;
    const auto box = Canvas::panelBounds(h.panels[61]);
    set(radius,box,0,{value, keys[Keys::radius], keys[Keys::increase], keys[Keys::decrease], hints.active},[&](Canvas c){
        c.panel(h.panels[61]);
        if (hints.active || (!hints.names[Keys::radius].empty() && hints.names[Keys::radius] != "R")) {
            auto text = hints.active ? shortcut(h,hints,Keys::increase) + " " + shortcut(h,hints,Keys::decrease)
                                     : shortcut(h,hints,Keys::radius) + " " + localization::ui(h.language,"Radius");
            if (value >= 0) text += " " + std::to_string(value);
            c.text(h, localization::encode(text), box.x+3, 39, 0x31, box.x+box.width-3, true);
            return;
        }
        auto label=localization::translate(h.language,h.radiusLabel);
        if (value>=0) label=decimal(label,value,1);
        else label.pop_back();
        c.text(h,label,236,39);
    });
}

void HudInstruments::drawWeapons(const HudResources& h,const HudReadouts& state) {
    const auto& active=panels(state);
    const auto* weapons=state.mode==HudMode::weapons ? state.weapons : nullptr;
    for (unsigned i=0;i<7;++i) {
        const auto slot=Slot(weaponRow+i);
        if (!weapons || !active.open(18+i)) {hide(slot); continue;}
        const auto& panel=h.panels[18+i];
        const bool selected=i==weapons->selected();
        set(slot,Canvas::panelBounds(panel),0,{selected},[&](Canvas c){
            c.panel(panel);
            c.text(h,weapons->catalog[i].nameGlyphs,36,27+14*i,selected?0x3d:0x31);
        });
    }
    constexpr WeaponSupply supply[]={WeaponSupply::homing,WeaponSupply::rockets,WeaponSupply::plasma};
    for (int i=0;i<3;++i) {
        const auto slot=Slot(weaponAmmo+i);
        if (!weapons || !state.player || !active.open(25+i)) {hide(slot); continue;}
        const auto& panel=h.panels[25+i];
        const int steps=weapons->charge(supply[i],*state.player)>>11;
        set(slot,Canvas::panelBounds(panel),254,{steps},[&](Canvas c){
            c.panel(panel);
            c.piece(h.bank.pieces[i],34+48*i,137);
            c.fill(30+48*i,168-steps,4,steps+1,h.gauge_colors[steps>>3]);
        });
    }
    if (weapons && active.open(28)) {
        const auto& p=h.panels[28];
        const auto id=weapons->selected();
        set(weaponIcon,Canvas::panelBounds(p),254,{int(id)},[&](Canvas c){
            c.panel(p);
            c.piece(h.bank.pieces[40+id],188,33);
        });
    } else hide(weaponIcon);
    if (weapons && active.open(29)) {
        const auto& p=h.panels[29];
        const auto id=weapons->selected();
        set(weaponStats,Canvas::panelBounds(p),0,{int(id)},[&](Canvas c){
            c.panel(p);
            for (unsigned i=0;i<5;++i) {
                c.text(h,h.weaponHeadings[i],172,89+8*i);
                c.text(h,weapons->catalog[id].fieldGlyphs[i],244,89+8*i);
            }
        });
    } else hide(weaponStats);
}

void HudInstruments::drawRadar(const HudResources& h,const Level& level,CameraPose pose,ColumnRay direction,
                               std::uint64_t ticks,const HudReadouts& state) {
    const auto status=state.radar();
    if (state.mode!=HudMode::attack || !panels(state).open(16) || status==InstrumentStatus::offline) {
        hide(radarFace); hide(radarDots); return;
    }
    const int phase=(ticks>>4)&15;
    const bool healthy=status==InstrumentStatus::healthy;
    const int sin=direction.dy,cos=direction.dx;
    // A9C2h draws two 42-pixel radii about (160,51). Contact crosses reach row 53.
    const Rect bounds{160-42,51-42,2*42+1,53-(51-42)+1};
    set(radarFace,bounds,254,{std::min(phase,10),cos,sin,healthy},[&](Canvas c){
        c.piece(h.bank.pieces[3],121,12);
        if (phase<10) c.piece(h.bank.pieces[76+phase],121,12);
        if (healthy) {
            // Reflect before fixed-point rounding. Check the original values before negation.
            if (sin < -65536 || sin > 65536 || cos < -65536 || cos > 65536) {
                throw std::invalid_argument("Invalid radar direction");
            }
            const auto radius = vortex::math::scaleDirection16(42, sin < 0 ? -cos : cos, std::abs(sin));
            const int a=int(radius.y),b=int(radius.x);
            c.line(160-b,51-a,160,51,2,vortex::VerticalEndpoint::ExcludeBottom);
            c.line(160+(b<0?-a:a),51-std::abs(b),160,51,2,vortex::VerticalEndpoint::ExcludeBottom);
        }
    });
    radarPoints_.clear();
    for (const auto& entity:level.instances().entities) {
        if ((entity.dispatch()&7)>=4 || (entity.flags()&1)) continue;
        const auto x = std::int64_t(entity.x()) - pose.x;
        const auto y = std::int64_t(entity.y()) - pose.y;
        if (x< -0xa0000 || x>=0xa0000 || y< -0xa0000 || y>=0xa0000) continue;
        const auto point=vortex::math::projectFixed16(x,y,cos,sin);
        if (point.depth<0) continue;
        const int px=160+int(point.lateral/0x599a);
        const int py=52-int(point.depth/0x599a);
        radarPoints_.push_back(px);
        radarPoints_.push_back(py);
        radarPoints_.push_back(healthy && entity.allied() ? 15 : 14);
    }
    set(radarDots,bounds,0,radarPoints_,[&](Canvas c){
        for (unsigned i=0;i<radarPoints_.size();i+=3) {
            const int x=radarPoints_[i],y=radarPoints_[i+1],color=radarPoints_[i+2];
            c.line(x-1,y,x+1,y,color);
            c.line(x,y-1,x,y+1,color);
        }
    });
}

void HudInstruments::drawSight(const HudResources& h,const HudReadouts& state) {
    const bool attack=state.weapons && state.mode==HudMode::attack && panels(state).open(17) && state.radar()!=InstrumentStatus::offline;
    const auto* sight=attack && state.sight && state.sight->selection==state.weapons->selected() ? state.sight : nullptr;
    const bool identify=state.radar()==InstrumentStatus::healthy;
    const bool multiple=attack && state.weapons->selected()==6;
    const unsigned label=sight ? sight->recentSlot(0) : 0;
    const auto* labelTarget=sight && sight->locks[label] ? &*sight->locks[label] : nullptr;
    // A4D2h draws the prospective target on the scene page. A579h returns
    // to the helmet page after an identified box of ordinary size.
    int offset=labelTarget ? state.sceneRowOffset : 0;
    if (sight && sight->candidate && (!labelTarget || sight->candidate->entity!=labelTarget->entity)) {
        const auto& t=*sight->candidate;
        if (t.depth <= 0) throw std::invalid_argument("Invalid HUD contact depth");
        const int halfSize = static_cast<int>(scene_size_numerator / t.depth);
        drawContact(aimCandidate,h,{t.column,halfSize,t.friendly},state.sceneRowOffset,identify);
        if (halfSize<=2 || halfSize+7>=82) offset=state.sceneRowOffset;
    } else hide(aimCandidate);
    if (offset < -HudScreen::height || offset >= HudScreen::height) {
        for (int slot = sightMark; slot < weaponRow; ++slot) hide(Slot(slot));
        return;
    }
    const auto column = [&](const SightCandidate* target) {
        if (!sight) return scene_width / 2;
        const int x = multiple && target ? target->column : sight->column;
        if (unsigned(x) >= scene_width) throw std::invalid_argument("Invalid HUD sight column");
        return std::clamp(project(x),0,scene_width-1);
    };
    for (unsigned i=0;i<4;++i) {
        // The last acquired slot is painted first at A85Ch.
        const unsigned index=multiple && sight ? sight->recentSlot(i) : i;
        const auto slot=Slot(sightMark+i);
        const auto info=Slot(targetInfo+i);
        const bool locked=sight && sight->locks[index];
        if (!attack || (i && !locked)) { hide(slot); hide(info); continue; }

        const int center = HudResources::visor_x + column(locked ? &*sight->locks[index] : nullptr);
        if (locked && identify) {
            const auto& target=*sight->locks[index];
            if (target.depth < 0) throw std::invalid_argument("Invalid HUD contact depth");
            const int distance = static_cast<int>(std::min<std::int64_t>(9999, target.depth >> 10));
            const int y = 109 + offset + 6 * static_cast<int>(i);
            set(info,{center-19,66+offset,55,y+5-(66+offset)},0,{distance,target.friendly,multiple},[&](Canvas c){
                if (!multiple) c.text(h,target.friendly?h.friendlyLabel:h.hostileLabel,center-15,66+offset);
                c.text(h,decimal(h.distanceLabel,distance,4),center-19,y);
            });
        } else hide(info);
        set(slot,{center-10,79+offset,21,22},0,{locked},[&](Canvas c){
            const int color=locked ? 14 : 4;
            for (int x:{center-10,center+10}) c.line(x,79+offset,x,100+offset,color);
            if (locked) {
                for (int d:{-1,1}) {
                    c.line(center+10*d,79+offset,center+5*d,84+offset,color);
                    c.line(center+10*d,100+offset,center+5*d,95+offset,color);
                }
            } else {
                for (int y:{79+offset,100+offset}) for (int x:{center-10,center+5}) c.line(x,y,x+4,y,color);
            }
        });
    }
    if (attack) {
        const bool loading=state.weapons->reload_ticks()!=0;
        const int x = 17 + column(labelTarget);
        set(lockStatus,{x,73+offset,40,5},0,{bool(labelTarget)},[&](Canvas c){c.text(h,h.lockStatus[bool(labelTarget)],x,73+offset);});
        set(armingStatus,{x,102+offset,40,5},0,{loading},[&](Canvas c){c.text(h,h.armingStatus[loading],x,102+offset);});
    } else { hide(armingStatus); hide(lockStatus); }
}

void HudInstruments::drawInventory(const HudResources& h,const HudReadouts& state) {
    const auto& active=panels(state);
    for (unsigned i=0;i<Inventory::capacity;++i) {
        const auto slot=Slot(inventoryRow+i);
        if (!active.open(30+i) || !state.inventory || !state.items) { hide(slot); continue; }
        const auto& panel=h.panels[30+i];
        const auto id=state.inventory->slots()[i];
        const bool selected=i==state.inventory->selected();
        set(slot,Canvas::panelBounds(panel),0,{id,selected},[&](Canvas c){
            c.panel(panel);
            const auto& name=id==Inventory::empty ? h.emptySlot : state.items->items.at(id).name;
            c.text(h,name,36,30+14*i,selected?0x3d:0x31);
        });
    }
    if (active.open(40) && state.inventory && state.items) {
        const auto& panel=h.panels[40];
        const auto id=state.inventory->slots()[state.inventory->selected()];
        set(inventoryIcon,Canvas::panelBounds(panel),254,{id},[&](Canvas c){
            c.panel(panel);
            if (id==Inventory::empty) return;
            const auto icon=state.items->items.at(id).iconPiece;
            if (!icon) return;
            c.piece(h.bank.pieces.at(*icon),188,29);
            if (*icon==39) localization::security_card(h,c,188,29);
        });
    } else hide(inventoryIcon);
    for (unsigned i=0;i<2;++i) {
        const auto slot=i==0?inventoryDrop:inventoryUse;
        if (!active.open(41+i)) { hide(slot); continue; }
        const auto& panel=h.panels[41+i];
        const auto key = i == 0 ? HudShortcuts::drop : HudShortcuts::use;
        set(slot,Canvas::panelBounds(panel),0,{state.shortcuts.codes[key], state.shortcuts.modern},[&](Canvas c){
            c.panel(panel);
            const int y=95+14*i;
            if (legend(c, h, state.shortcuts, key, i ? "U" : "D", i ? "Use" : "Drop", panel, y)) return;
            c.text(h,h.inventoryCommands[2*i],i==0?222:224,y,0x3d);
            c.text(h,h.inventoryCommands[2*i+1],i==0?227:228,y);
        });
    }
}

void HudInstruments::drawSystems(const HudResources& h,const HudReadouts& state) {
    const auto& active=panels(state);
    const auto selected=state.selectedSystem;
    for (unsigned i=0;i<8;++i) {
        const auto slot=Slot(systemLabel+i);
        if (!active.open(43+i)) {hide(slot);continue;}
        const auto& panel=h.panels[43+i];
        set(slot,Canvas::panelBounds(panel),0,{i==selected},[&](Canvas c){
            c.panel(panel);
            c.text(h,h.systemNames[i],36,27+14*i,i==selected?0x3d:0x31);
        });
    }
    if (active.open(51) && selected >= h.systemNames.size()) {
        throw std::out_of_range("Invalid HUD system");
    }
    const unsigned diagram = state.female ? 14 : 5;
    const auto& base=h.bank.pieces[diagram];
    if (active.open(51))
        set(systemDiagram,{142,37,int(base.width),int(base.height)},254,{int(selected),int(diagram)},[&](Canvas c){
            c.piece(base,142,37);
            c.piece(h.bank.pieces[diagram+1+selected],142,37);
        });
    else hide(systemDiagram);
    if (state.player && active.open(52)) {
        const auto& panel=h.panels[52];
        const int height=1+(state.player->condition(static_cast<SuitSystem>(selected))>>10);
        set(systemGauge,Canvas::panelBounds(panel),0,{height},[&](Canvas c){
            c.panel(panel);
            c.fill(218,128-height,4,height,h.gauge_colors[(height-1)>>4]);
        });
    } else hide(systemGauge);
}

void HudInstruments::drawPortrait(const HudResources& h,const HudReadouts& state,std::uint64_t elapsed) {
    const bool step=portraitInterval_.advance(elapsed,25);
    if (state.speaker) {
        const auto s=*state.speaker;
        if (state.face) {
            face_.eyes=(*state.face)[0];
            face_.mouth=(*state.face)[1];
        } else if (!speaker_ || speaker_->messageId!=s.messageId || speaker_->bank!=s.bank) {
            face_={};
        } else if (step) {
            if (!state.randomByte) throw std::logic_error("Active HUD portrait requires DOS random source");
            face_.next(h,state.randomByte);
        }
        speaker_=s;
        set(portrait, Canvas::portraitBounds, -1, {int(s.bank), face_.eyes, face_.mouth}, [&](Canvas c) {
            c.portrait(h, s.bank, face_.eyes, face_.mouth);
        });
    } else if (state.noise) {
        speaker_.reset();
        constexpr auto box = Canvas::portraitBounds;
        set(portrait, box, -1, {-1, int(state.noiseRevision)}, [&](Canvas c) {
            c.image(state.noise->data(), box.width, box.height, box.x, box.y, -1);
        });
    } else { speaker_.reset(); hide(portrait); }
}

void HudInstruments::repaint(const std::array<std::uint32_t,256>& palette,const std::vector<std::uint32_t>& background,
                             std::vector<std::uint32_t>& layer) {
    layers_.repaint(width_,HudScreen::height,palette,background,layer);
}

void HudInstruments::drawLabels(const HudResources& h, const HudReadouts& state) {
    set(mode,{0,13,28,5},0,{},[&](Canvas c){c.text(h,h.modeLabel,0,13);});
    if (state.controller()==InstrumentStatus::offline || state.compact) hide(modeName);
    else set(modeName,{28,8,110,7},0,{int(state.mode)},[&](Canvas c){
        c.text(h,h.modeNames.at(unsigned(state.mode)),28,10);
    });
    if (lastMessage_ != state.message || lastInk_ != state.messageInk) {
        hide(message);
        lastMessage_.clear();
        if (!state.message.empty()) {
            const int extent = Canvas::textRun(h, state.message).height(8, 5);
            set(message, {28, 0, 280, std::min(180, extent+2)}, 0, {}, [&](Canvas canvas) {
                canvas.text(h, state.message, 28, 2, int(state.messageInk));
            });
            lastMessage_ = state.message;
        }
        lastInk_ = state.messageInk;
    }

    const auto& hints = state.shortcuts;
    if (lastAction_ != hints.action) {
        hide(prompt);
        lastAction_ = hints.action;
    }
    if (!hints.modern || (!hints.active && hints.action.empty()) ||
        (!state.message.empty() && Canvas::textRun(h,state.message).lines() > 1)) hide(prompt);
    else {
        const auto key = !hints.active ? HudShortcuts::interact :
                         hints.pinned ? HudShortcuts::toggle : HudShortcuts::hold;
        // Leave the upper radar arc (118..202) and search inset unobstructed.
        const int x = state.mode == HudMode::attack ? 206 : 141;
        constexpr int width = 94;
        set(prompt, {x,8,width,7}, 0, {hints.codes[key],int(key),x}, [&](Canvas c) {
            const auto verb = localization::ui(h.language, hints.active ? "HUD active" : hints.action);
            const auto label = localization::encode(shortcut(h,hints,key) + " - " + verb);
            const int extent = std::min(width, localization::hud_run(h,label).width() + 4);
            c.fill(x,8,extent,7,10);
            c.text(h, label, x+2, 10, 0x3d, x+width-2, true);
        });
    }
    if (state.speakerNearby) {
        const auto& piece=h.bank.pieces[61];
        set(talkIcon,{272,134,int(piece.width),int(piece.height)},254,{},[&](Canvas c){c.piece(piece,272,134);});
    } else hide(talkIcon);
    if (state.groundItem && state.items) {
        const auto id=*state.groundItem;
        set(groundName,{28,15,276,7},0,{id},[&](Canvas c){
            c.text(h,state.items->items.at(id).name,28,17);
        });
    } else hide(groundName);
    if (state.pickupHint) {
        const auto& piece=h.bank.pieces[31];
        set(pickupIcon,{272,155,int(piece.width),int(piece.height)},254,{},[&](Canvas c){c.piece(piece,272,155);});
    } else hide(pickupIcon);
}

void HudInstruments::drawNavigation(const HudResources& h, const Level& level, CameraPose pose,
                                    ColumnRay direction, unsigned stridePhase, const HudReadouts& state,
                                    bool blink) {
    const bool large = state.mode == HudMode::automap;
    if ((!large && state.mode != HudMode::search) ||
        state.controller() == InstrumentStatus::offline || state.compact) {
        for (int slot = map; slot <= radius; ++slot) hide(Slot(slot));
        return;
    }

    if (panels(state).open(large ? 4 : 1)) {
        drawMap(h, level, pose, state, blink);
    } else {
        for (auto slot : {map, places, marks, marker}) hide(slot);
    }
    if (large) {
        for (auto slot : {compass, stride, contact}) hide(slot);
        drawAutomap(h, pose, direction, state);
    } else {
        drawSearch(h, pose, stridePhase, state);
        for (auto slot : {coordinateX, coordinateY, needle, mapButtons, radius}) hide(slot);
    }
}

void HudInstruments::drawCountdown(const HudResources& h, const Level& level, const HudReadouts& state) {
    const auto timer=level.countdown();
    if (timer && !state.speaker && !state.noise) {
        // 1766h writes FFh behind every glyph column on the lower VGA page.
        const auto text=[&](Slot slot,int x,int y,const Bytes& label,int minutes,int seconds) {
            const int width=Canvas::textRun(h,label).width();
            set(slot,{x,y,width,5},-1,{minutes,seconds},[&](Canvas c){c.text(h,label,x,y);});
        };
        text(timerTitle,250,196,h.countdownLabel,0,0);
        auto digits=h.countdownTime;
        const auto minutes=(*timer)[0],seconds=(*timer)[1];
        write_digits(digits, 0, minutes, 2);
        write_digits(digits, 3, seconds, 2);
        text(timerValue,260,205,digits,minutes,seconds);
    } else { hide(timerTitle); hide(timerValue); }
}

void HudInstruments::drawCursor(const HudResources& h, const HudReadouts& state) {
    if (!state.cursor) {
        hide(cursor);
        return;
    }
    const auto hit = vortex::input::firstRegion(*state.cursor, h.cursor_regions);
    if (!hit) {
        hide(cursor);
        return;
    }
    const int x = (*state.cursor)[0] - 7, y = (*state.cursor)[1] - 7;
    const auto icon = h.cursor_regions[*hit].cursor;
    set(cursor, {x, y, 16, 16}, 0, {int(icon)}, [&](Canvas canvas) {
        canvas.image(h.cursors.at(icon).data(), 16, 16, x, y, 0);
    });
}

bool HudInstruments::update(const HudResources& h,const Level& level,CameraPose pose,ColumnRay direction,
                            unsigned stridePhase,std::uint64_t ticks,const HudReadouts& state,
                            const std::array<std::uint32_t,256>& palette,
                            const std::vector<std::uint32_t>& background,std::vector<std::uint32_t>& layer,
                            double magnification) {
    magnification_=magnification;
    const auto light=state.shades ? level.ambient_light(pose.x>>16,pose.y>>16) : 0;
    const auto next=first_person_weapon(h,state,light,width_,frame_);
    const VisorPiece cover{&h.bank.pieces[h.frame_piece],h.frame_x,h.frame_y};
    layers_.setPieces(next,classic() ? cover : VisorPiece{});
    const bool blink=(ticks&32)!=0; // 61BEh adds four per IRQ to the eight-bit counter.
    const auto sample=clock_.periods(ticks,4,true);
    if (!state.playback) standalone_.advance(h,state,sample.elapsed,level,pose,
                                            unsigned(std::min<std::uint64_t>(32,sample.steps)));
    const auto& active=panels(state);
    drawTransitions(h,active);
    drawLabels(h, state);
    drawGauges(h,state,blink);

    if (state.compact) {
        const auto& icon=h.bank.pieces.at(32+unsigned(state.mode));
        set(compactIcon,{12,2,int(icon.width),int(icon.height)},254,{int(state.mode)},
            [&](Canvas c){c.piece(icon,12,2);});
        for (int slot=transition;slot<map;++slot) hide(Slot(slot));
    } else hide(compactIcon);
    drawNavigation(h, level, pose, direction, stridePhase, state, blink);
    drawRadar(h,level,pose,direction,ticks,state);
    drawSight(h,state);
    drawWeapons(h,state);
    drawInventory(h,state);
    drawSystems(h,state);
    drawCountdown(h, level, state);
    drawPortrait(h,state,sample.elapsed);
    drawCursor(h, state);
    repaint(palette,background,layer);
    return next[2].piece==&h.bank.pieces[29];
}
}
