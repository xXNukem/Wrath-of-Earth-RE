#include "render/hud_canvas.h"
#include "player/inventory.h"
#include "render/hud_instruments.h"
#include "world/level.h"
#include <vortex/core/graphics/frame_operations.h>
#include <vortex/core/graphics/integer_line.h>
#include <vortex/core/math/fixed_point.h>
#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
using Rect=vortex::IndexedRect;
using Bytes=std::vector<std::uint8_t>;

Rect intersection(Rect a, Rect b) {
    const int x=std::max(a.x,b.x), y=std::max(a.y,b.y);
    return {x,y,std::max(0,std::min(a.x+a.width,b.x+b.width)-x),
                std::max(0,std::min(a.y+a.height,b.y+b.height)-y)};
}

using Canvas=HudCanvas;

Rect panelBounds(const HudResources::Panel& p) {
    return {int(4*p.byteX+3),int(p.centerY)-int(p.halfHeight)-1,
            int(p.halfWidthBytes*8+2),int(p.halfHeight*2+2)};
}

Bytes decimal(Bytes label,unsigned value,unsigned digits) {
    if (label.size()<digits) throw std::logic_error("Invalid numeric HUD template");
    for (unsigned i=0;i<digits;++i) {
        label[label.size()-1-i]=std::uint8_t(26+value%10);
        value/=10;
    }
    return label;
}
}

template<class Draw,class Signature>
void HudInstruments::set(Slot slot,Rect box,int key,const Signature& signature,Draw draw) {
    auto& p=patches_[slot];
    const auto old=p.box;
    const bool same=box.x==old.x && box.y==old.y && box.width==old.width && box.height==old.height;
    if (same && std::equal(signature.begin(),signature.end(),p.signature.begin(),p.signature.end())) return;
    if (!same && old.width) dirty_.push_back(old);
    p.box=box;
    p.key=key;
    p.signature.assign(signature.begin(),signature.end());
    p.pixels.assign(std::size_t(box.width)*box.height,static_cast<std::uint8_t>(key));
    draw(Canvas{box,p.pixels});
    dirty_.push_back(box);
}

void HudInstruments::hide(Slot slot) {
    auto& p=patches_[slot];
    if (p.box.width) dirty_.push_back(p.box);
    p.box={};
    p.signature.clear();
}

void HudInstruments::reset() {
    for (int i=0;i<count;++i) hide(Slot(i));
    for (const auto& piece:weapons_) if (piece.piece) dirty_.push_back(piece.bounds());
    weapons_={};
    firstUpdate_=true;
    lastTicks_=0;
    standalone_={};
    speaker_.reset();
    portraitInterval_={};
    legend_.reset();
    lastMessage_.clear();
    lastMarks_={};
}

void HudInstruments::drawMap(const HudResources& h,const Level& level,CameraPose pose,
                             const HudReadouts& state,bool blink) {
    const bool large=state.mode==HudMode::automap;
    const int cells=large?64:16, size=large?2:4;
    const auto& panel=h.panels[large?4:1];
    const Rect bounds=panelBounds(panel);
    const int x0=bounds.x+1, y0=bounds.y+bounds.height-1-size;
    const int px=pose.x>>16, py=pose.y>>16;
    const int lead=large?32:7;
    const auto origin=large && state.mapOrigin ? *state.mapOrigin : HudPoint{px-lead,py-lead};
    const int col=std::clamp(origin[0],0,128-cells),row=std::clamp(origin[1],0,128-cells);
    const auto revision=state.exploredCell ? state.explorationRevision : level.exploration_revision();
    if (mapRevision_!=revision) {
        hide(map);
        mapRevision_=revision;
    }
    set(map,bounds,0,{col,row},[&](Canvas c){
        c.panel(panel);
        for (int y=0;y<cells;++y) for (int x=0;x<cells;++x) {
            const auto cell=state.exploredCell ? state.exploredCell(col+x,row+y) : level.attribute(col+x,row+y,6);
            const int kind=(cell&14)>>1;
            const int color=kind==0?10:kind==1?5:3;
            for (int j=0;j<size;++j)
                for (int i=0;i<size;++i)
                    if (kind>=2 || ((i+j)&1)==0) c.dot(x0+x*size+i,y0-y*size+j,color);
        }
    });
    if (state.mapMarks!=lastMarks_) {
        hide(marks);
        lastMarks_=state.mapMarks;
    }
    if (std::any_of(lastMarks_.begin(),lastMarks_.end(),[](const auto& p){return bool(p);}))
        set(marks,{bounds.x,bounds.y,bounds.width+8,bounds.height+4},0,{col,row},[&](Canvas c){
            for (unsigned n=0;n<lastMarks_.size();++n) if (const auto& point=lastMarks_[n]) {
                const int dx=(*point)[0]-col,dy=(*point)[1]-row;
                if (unsigned(dx)>=unsigned(cells) || unsigned(dy)>=unsigned(cells)) continue;
                const int x=x0+dx*size,y=y0-dy*size;
                for (int j=0;j<size;++j) c.line(x,y+j,x+size-1,y+j,13);
                c.text(h,{std::uint8_t(n)},large?x+4:x+6,y,0x3d);
            }
        });
    if (large) {
        if (!legend_) legend_=level.map_legend();
        set(places,{96,28,212,142},0,{col,row},[&](Canvas c){
            c.text(h,legend_->title,96,28,0x3d);
            for (const auto& place:legend_->places) {
                const int dx=int(place.x)-col,dy=int(place.y)-row;
                if (unsigned(dx)>=unsigned(cells) || unsigned(dy)>=unsigned(cells)) continue;
                const int x=x0+dx*2,y=y0-dy*2;
                c.line(x,y,x+1,y,13);
                c.line(x,y+1,x+1,y+1,13);
                c.text(h,place.name,x+4,y,0x3d);
            }
        });
    } else hide(places);
    if (!blink && unsigned(px-col)<unsigned(cells) && unsigned(py-row)<unsigned(cells))
        set(marker,{x0+(px-col)*size,y0-(py-row)*size,size,size},0,{state.alternateMarker},[&](Canvas c){
            std::fill(c.pixels.begin(),c.pixels.end(),state.alternateMarker?15:14);
        });
    else hide(marker);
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
        set(slot,panelBounds(p),0,{int(phase)},[&](Canvas c){c.panel(p);});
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
        set(slot,{h.gauge_x[i],h.gauge_bottom-height+1,4,height},0,{color},[&](Canvas c){
            std::fill(c.pixels.begin(),c.pixels.end(),color);
        });
    }
}

void HudInstruments::drawSearch(const HudResources& h,CameraPose pose,unsigned stridePhase,const HudReadouts& state) {
    const auto& active=panels(state);
    const int heading=((pose.heading>>5)+active.drift())&127;
    if (!active.open(2)) hide(compass);
    else set(compass,{137,64,47,12},0,{heading},[&](Canvas c){
        for (int i=0;i<h.compass_columns;++i) {
            const auto& column=h.compass[(heading+128-23+i)%128];
            for (int j=0;j<12;++j) c.dot(h.compass_right-i,h.compass_bottom-j,column[j]);
        }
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

void HudInstruments::drawContact(Slot slot,const HudResources& h,HudContact t,int offset,bool identify) {
    const int k=t.halfSize, x=t.center+32;
    if (k<=2 || k>81 || unsigned(t.center)>=256) {hide(slot);return;}
    const int left=std::max(x-k,16),right=std::min(x+k,304);
    const int top=std::max(0,83-k+offset);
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
        set(slot,panelBounds(h.panels[panel]),0,{int(value)},[&](Canvas c){
            c.panel(h.panels[panel]); c.text(h,decimal(label,value,4),44,y);
        });
    };
    number(coordinateX,5,39,pose.x>>10,h.xLabel);
    number(coordinateY,6,53,pose.y>>10,h.yLabel);
    const int sin=vortex::math::fixedFloor<65536>(std::int64_t(direction.dy)*20);
    const int cos=vortex::math::fixedFloor<65536>(std::int64_t(direction.dx)*20);
    if (!active.open(7)) hide(needle);
    else set(needle,{236,68,50,62},254,{sin,cos,int(state.controller())},[&](Canvas c){
        c.piece(h.bank.pieces[4],241,68);
        if (state.controller()==InstrumentStatus::healthy) c.line(260+cos,100-sin,260+vortex::math::fixedFloor<2>(-cos),
               100+vortex::math::fixedFloor<2>(sin),2,vortex::VerticalEndpoint::ExcludeBottom);
    });
    constexpr int buttonPanels[]={9,10,11,12,13,14,15,54};
    int mask=0;
    for (unsigned i=0;i<8;++i) if (active.open(buttonPanels[i])) mask|=1<<i;
    set(mapButtons,{31,63,63,103},254,{mask},[&](Canvas c){
        const int ids[]={24,25,26,23,27};
        const int x[]={36,56,76,56,56},y[]={128,128,128,107,148};
        for (int i=0;i<5;++i) if (mask&(1<<i)) {c.panel(h.panels[9+i]); c.piece(h.bank.pieces[ids[i]],x[i],y[i]);}
        const int panels[]={14,15,54},lines[]={95,81,67},starts[]={56,57,56};
        for (int i=0;i<3;++i) if (mask&(1<<(5+i))) {
            c.panel(h.panels[panels[i]]);
            c.text(h,h.mapCommands[2*i],52,lines[i],0x3d);
            c.text(h,h.mapCommands[2*i+1],starts[i],lines[i]);
        }
    });
    if (!active.open(61)) {hide(radius);return;}
    const int value=state.sonar?state.sonar->radius():-1;
    set(radius,panelBounds(h.panels[61]),0,{value},[&](Canvas c){
        c.panel(h.panels[61]);
        auto label=h.radiusLabel;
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
        set(slot,panelBounds(panel),0,{selected},[&](Canvas c){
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
        set(slot,panelBounds(panel),254,{steps},[&](Canvas c){
            c.panel(panel);
            c.piece(h.bank.pieces[i],34+48*i,137);
            for (int x=30+48*i;x<34+48*i;++x) c.line(x,168-steps,x,168,h.gauge_colors[steps>>3]);
        });
    }
    if (weapons && active.open(28)) {
        const auto& p=h.panels[28];
        const auto id=weapons->selected();
        set(weaponIcon,panelBounds(p),254,{int(id)},[&](Canvas c){
            c.panel(p);
            c.piece(h.bank.pieces[40+id],188,33);
        });
    } else hide(weaponIcon);
    if (weapons && active.open(29)) {
        const auto& p=h.panels[29];
        const auto id=weapons->selected();
        set(weaponStats,panelBounds(p),0,{int(id)},[&](Canvas c){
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
    const auto project=[](int value,int basis) {
        return int(vortex::math::fixedFloor<65536>(std::int64_t(value)*basis));
    };
    const int phase=(ticks>>4)&15;
    const bool healthy=status==InstrumentStatus::healthy;
    const int sin=direction.dy,cos=direction.dx;
    // A9C2h draws two 42-pixel radii about (160,51). Contact crosses reach row 53.
    const Rect bounds{160-42,51-42,2*42+1,53-(51-42)+1};
    set(radarFace,bounds,254,{std::min(phase,10),cos,sin,healthy},[&](Canvas c){
        c.piece(h.bank.pieces[3],121,12);
        if (phase<10) c.piece(h.bank.pieces[76+phase],121,12);
        if (healthy) {
            const int a=project(42,std::abs(sin)), b=project(42,sin<0?-cos:cos);
            c.line(160-b,51-a,160,51,2,vortex::VerticalEndpoint::ExcludeBottom);
            c.line(160+(b<0?-a:a),51-std::abs(b),160,51,2,vortex::VerticalEndpoint::ExcludeBottom);
        }
    });
    radarPoints_.clear();
    for (const auto& entity:level.instances().entities) {
        if ((entity.dispatch()&7)>=4 || (entity.flags()&1)) continue;
        const int x=entity.x()-int(pose.x),y=entity.y()-int(pose.y);
        if (x< -0xa0000 || x>=0xa0000 || y< -0xa0000 || y>=0xa0000) continue;
        const int depth=project(x,cos)+project(y,sin);
        if (depth<0) continue;
        const int px=160+(project(x,sin)-project(y,cos))/0x599a;
        const int py=52-depth/0x599a;
        radarPoints_.push_back(px);
        radarPoints_.push_back(py);
        radarPoints_.push_back(healthy && (entity.flags()&0x80) ? 15 : 14);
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
    const auto* labelTarget=sight && sight->locks[sight->labelSlot] ? &*sight->locks[sight->labelSlot] : nullptr;
    // A4D2h draws the prospective target on the scene page. A579h returns
    // to the helmet page after an identified box of ordinary size.
    int offset=labelTarget ? state.sceneRowOffset : 0;
    if (sight && sight->candidate && (!labelTarget || sight->candidate->entity!=labelTarget->entity)) {
        const auto& t=*sight->candidate;
        const int halfSize=0x5b0000/t.depth;
        drawContact(aimCandidate,h,{t.column,halfSize,t.friendly},state.sceneRowOffset,identify);
        if (halfSize<=2 || halfSize+7>=82) offset=state.sceneRowOffset;
    } else hide(aimCandidate);
    for (unsigned i=0;i<4;++i) {
        // The last acquired slot is painted first at A85Ch.
        const unsigned index=multiple && sight ? (sight->labelSlot+4-i)%4 : i;
        const auto slot=Slot(sightMark+i);
        const auto info=Slot(targetInfo+i);
        const bool locked=sight && sight->locks[index];
        if (!attack || (i && !locked)) { hide(slot); hide(info); continue; }

        int center=32+(sight ? sight->column : 128);
        if (multiple && locked) center=32+sight->locks[index]->column;
        if (locked && identify) {
            const auto& target=*sight->locks[index];
            const int distance=std::min<std::int64_t>(9999,target.depth>>10);
            const int y=109+offset+6*i;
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
        int x=17+(sight ? sight->column : 128);
        if (multiple && labelTarget) x=17+labelTarget->column;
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
        set(slot,panelBounds(panel),0,{id,selected},[&](Canvas c){
            c.panel(panel);
            const auto& name=id==Inventory::empty ? h.emptySlot : state.items->items.at(id).name;
            c.text(h,name,36,30+14*i,selected?0x3d:0x31);
        });
    }
    if (active.open(40) && state.inventory && state.items) {
        const auto& panel=h.panels[40];
        const auto id=state.inventory->slots()[state.inventory->selected()];
        set(inventoryIcon,panelBounds(panel),254,{id},[&](Canvas c){
            c.panel(panel);
            if (id==Inventory::empty) return;
            const auto icon=state.items->items.at(id).iconPiece;
            if (icon) c.piece(h.bank.pieces.at(*icon),188,29);
        });
    } else hide(inventoryIcon);
    for (unsigned i=0;i<2;++i) {
        const auto slot=i==0?inventoryDrop:inventoryUse;
        if (!active.open(41+i)) { hide(slot); continue; }
        const auto& panel=h.panels[41+i];
        set(slot,panelBounds(panel),0,{},[&](Canvas c){
            c.panel(panel);
            const int y=95+14*i;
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
        set(slot,panelBounds(panel),0,{i==selected},[&](Canvas c){
            c.panel(panel);
            c.text(h,h.systemNames[i],36,27+14*i,i==selected?0x3d:0x31);
        });
    }
    const auto& base=h.bank.pieces[5];
    if (active.open(51))
        set(systemDiagram,{142,37,int(base.width),int(base.height)},254,{int(selected)},[&](Canvas c){
            c.piece(base,142,37);
            c.piece(h.bank.pieces[6+selected],142,37);
        });
    else hide(systemDiagram);
    if (state.player && active.open(52)) {
        const auto& panel=h.panels[52];
        const int height=1+(state.player->condition(static_cast<SuitSystem>(selected))>>10);
        set(systemGauge,panelBounds(panel),0,{height},[&](Canvas c){
            c.panel(panel);
            for (int x=218;x<=221;++x) c.line(x,128-height,x,127,h.gauge_colors[(height-1)>>4]);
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
        const auto& frames=h.portraits.at(s.bank);
        set(portrait,{248,184,48,48},-1,{int(s.bank),face_.eyes,face_.mouth},[&](Canvas c){
            c.image(frames[face_.eyes].data(),48,27,248,184,-1);
            c.image(frames[face_.mouth].data()+48*27,48,21,248,211,-1);
        });
    } else if (state.noise) {
        speaker_.reset();
        set(portrait,{248,184,48,48},-1,{-1,int(state.noiseRevision)},[&](Canvas c){
            c.image(state.noise->data(),48,48,248,184,-1);
        });
    } else { speaker_.reset(); hide(portrait); }
}

void HudInstruments::repaint(const std::array<std::uint32_t,256>& palette,const std::vector<std::uint32_t>& background,
                             std::vector<std::uint32_t>& layer) {
    for (auto dirty:dirty_) {
        const auto area=intersection(dirty,{0,0,320,240});
        if (!area.width || !area.height) continue;
        const int start=320*area.y+area.x;
        vortex::blitNearest(background.data()+start,area.width,area.height,320,layer.data()+start,320,
                            area.width,area.height,0,0,1,1);
        for (const auto& piece:weapons_) {
            const auto part=intersection(area,piece.bounds());
            if (!part.width || !part.height) continue;
            piece.compose(part,palette,layer);
            frame_.compose(part,palette,layer);
        }
        for (const auto& p:patches_) {
            const auto r=intersection(area,p.box);
            if (!r.width || !r.height) continue;
            const Rect src{r.x-p.box.x,r.y-p.box.y,r.width,r.height};
            if (!vortex::composeIndexed({p.pixels.data(),p.box.width,p.box.height,palette.data(),nullptr,p.key},
                    p.box.width,src,layer.data(),320,240,320,r))
                throw std::logic_error("Invalid HUD instrument composition");
        }
    }
    dirty_.clear();
}

bool HudInstruments::update(const HudResources& h,const Level& level,CameraPose pose,ColumnRay direction,
                            unsigned stridePhase,std::uint64_t ticks,const HudReadouts& state,
                            const std::array<std::uint32_t,256>& palette,
                            const std::vector<std::uint32_t>& background,std::vector<std::uint32_t>& layer) {
    const bool large=state.mode==HudMode::automap;
    const auto light=state.shades ? level.attribute(pose.x>>16,pose.y>>16,0) : 0;
    const auto next=first_person_weapon(h,state,light);
    for (unsigned i=0;i<next.size();++i) if (!(next[i]==weapons_[i])) {
        if (weapons_[i].piece) dirty_.push_back(weapons_[i].bounds());
        if (next[i].piece) dirty_.push_back(next[i].bounds());
    }
    weapons_=next;
    frame_={&h.bank.pieces[h.frame_piece],h.frame_x,h.frame_y};
    const bool blink=(ticks&32)!=0; // 61BEh adds four per IRQ to the eight-bit counter.
    const auto elapsed=ticks>=lastTicks_?ticks-lastTicks_:0;
    const int steps=std::min<std::uint64_t>(32,(firstUpdate_?1:0)+ticks/4-std::min(ticks,lastTicks_)/4);
    firstUpdate_=false;
    lastTicks_=ticks;
    if (!state.playback) standalone_.advance(h,state,elapsed,level,pose,steps);
    const auto& active=panels(state);
    drawTransitions(h,active);
    set(mode,{0,13,28,5},0,{},[&](Canvas c){c.text(h,h.modeLabel,0,13);});
    if (state.controller()==InstrumentStatus::offline || state.compact) hide(modeName);
    else set(modeName,{28,10,110,5},0,{int(state.mode)},[&](Canvas c){
        c.text(h,h.modeNames.at(unsigned(state.mode)),28,10);
    });
    if (lastMessage_!=state.message || lastInk_!=state.messageInk) {
        lastInk_=state.messageInk;
        hide(message);
        lastMessage_=state.message;
        if (!lastMessage_.empty()) {
            const int rows=std::count(lastMessage_.begin(),lastMessage_.end(),0xfe)+1;
            set(message,{28,2,280,std::min(178,5+8*(rows-1))},0,{},[&](Canvas c){c.text(h,lastMessage_,28,2,int(lastInk_));});
        }
    }

    if (state.speakerNearby) {
        const auto& piece=h.bank.pieces[61];
        set(talkIcon,{272,134,int(piece.width),int(piece.height)},254,{},[&](Canvas c){c.piece(piece,272,134);});
    } else hide(talkIcon);
    if (state.groundItem && state.items) {
        const auto id=*state.groundItem;
        set(groundName,{28,17,276,5},0,{id},[&](Canvas c){
            c.text(h,state.items->items.at(id).name,28,17);
        });
    } else hide(groundName);
    if (state.pickupHint) {
        const auto& piece=h.bank.pieces[31];
        set(pickupIcon,{272,155,int(piece.width),int(piece.height)},254,{},[&](Canvas c){c.piece(piece,272,155);});
    } else hide(pickupIcon);
    drawGauges(h,state,blink);

    if (state.compact) {
        const auto& icon=h.bank.pieces.at(32+unsigned(state.mode));
        set(compactIcon,{12,2,int(icon.width),int(icon.height)},254,{int(state.mode)},
            [&](Canvas c){c.piece(icon,12,2);});
        for (int slot=transition;slot<map;++slot) hide(Slot(slot));
    } else hide(compactIcon);
    if ((!large && state.mode!=HudMode::search) || state.controller()==InstrumentStatus::offline || state.compact) {
        for (int slot=map;slot<=radius;++slot) hide(Slot(slot));
    } else {
        if (active.open(large?4:1)) drawMap(h,level,pose,state,blink);
        else for (auto slot:{map,places,marks,marker}) hide(slot);
        if (!large) {
            drawSearch(h,pose,stridePhase,state);
            for (auto slot:{coordinateX,coordinateY,needle,mapButtons,radius}) hide(slot);
        } else {
            for (auto slot:{compass,stride,contact}) hide(slot);
            drawAutomap(h,pose,direction,state);
        }
    }

    drawRadar(h,level,pose,direction,ticks,state);
    drawSight(h,state);
    drawWeapons(h,state);
    drawInventory(h,state);
    drawSystems(h,state);
    const auto timer=level.countdown();
    if (timer && !state.speaker && !state.noise) {
        // 1766h writes FFh behind every glyph column on the lower VGA page.
        const auto text=[&](Slot slot,int x,int y,const Bytes& label,int minutes,int seconds) {
            int width=0;
            for (auto c:label) width+=c==0xfd?4:h.glyphs.at(c).width+1;
            set(slot,{x,y,width,5},-1,{minutes,seconds},[&](Canvas c){c.text(h,label,x,y);});
        };
        text(timerTitle,250,196,h.countdownLabel,0,0);
        auto digits=h.countdownTime;
        const auto minutes=(*timer)[0],seconds=(*timer)[1];
        digits.at(0)=26+(minutes/10)%10; digits.at(1)=26+minutes%10;
        digits.at(3)=26+(seconds/10)%10; digits.at(4)=26+seconds%10;
        text(timerValue,260,205,digits,minutes,seconds);
    } else { hide(timerTitle); hide(timerValue); }
    drawPortrait(h,state,elapsed);
    if (state.cursor) {
        const int x=(*state.cursor)[0],y=(*state.cursor)[1];
        const auto r=std::find_if(h.cursor_regions.begin(),h.cursor_regions.end(),[&](const auto& region){
            return unsigned(x)>=region.left && unsigned(x)<=region.right &&
                   unsigned(y)>=region.top && unsigned(y)<=region.bottom;
        });
        if (r!=h.cursor_regions.end())
            set(cursor,{x-7,y-7,16,16},0,{int(r->cursor)},[&](Canvas c){c.image(h.cursors[r->cursor].data(),16,16,x-7,y-7,0);});
        else hide(cursor);
    } else hide(cursor);

    repaint(palette,background,layer);
    return weapons_[2].piece==&h.bank.pieces[29];
}
}
