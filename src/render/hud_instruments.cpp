#include "render/hud_canvas.h"
#include "player/inventory.h"
#include "render/hud_instruments.h"
#include "world/level.h"
#include <vortex/core/graphics/frame_operations.h>
#include <vortex/core/graphics/indexed_text.h>
#include <vortex/core/graphics/integer_line.h>
#include <vortex/core/math/fixed_point.h>
#include <algorithm>
#include <stdexcept>

namespace woe {
namespace {
using Rect=vortex::IndexedRect;
using Bytes=std::vector<std::uint8_t>;

using Canvas=HudCanvas;

Rect panelBounds(const HudResources::Panel& p) {
    return {int(4*p.byteX+3),int(p.centerY)-int(p.halfHeight)-1,
            int(p.halfWidthBytes*8+2),int(p.halfHeight*2+2)};
}

Bytes decimal(Bytes label,unsigned value,unsigned digits) {
    if (label.size()<digits) throw std::logic_error("Invalid numeric HUD template");
    vortex::visitDigits(value,digits,[&](unsigned i,unsigned digit) {
        label[label.size()-digits+i]=std::uint8_t(26+digit);
    });
    return label;
}
}

template<class Draw,class Signature>
void HudInstruments::set(Slot slot,Rect box,int key,const Signature& signature,Draw draw) {
    layers_.set(slot,box,key,signature,[&](auto& pixels){draw(Canvas{box,pixels});});
}

void HudInstruments::hide(Slot slot) {
    layers_.hide(slot);
}

void HudInstruments::reset() {
    layers_.clear();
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
    const Rect bounds=panelBounds(panel);
    const Rect annotations{bounds.x,bounds.y,bounds.width+8,bounds.height+4};
    const auto revision=state.exploredCell ? state.explorationRevision : level.exploration_revision();
    const vortex::GridMapLayers patches{{map,bounds},{marks,annotations},
        {places,large?Rect{96,28,212,142}:Rect{}},marker,0,
        blink?std::nullopt:std::optional{std::uint8_t(state.alternateMarker?15:14)}};
    (large?fullMap:insetMap).compose(layers_,patches,{bounds.x+1,bounds.y+1},
        {int(pose.x>>16),int(pose.y>>16)},large?state.mapOrigin:std::nullopt,revision,state.mapMarks,
        [&](Canvas c){c.panel(panel);},
        [&](int x,int y) {
            const auto cell=state.exploredCell ? state.exploredCell(x,y) : level.attribute(x,y,6);
            const int kind=(cell&14)>>1;
            return vortex::MapTile{std::uint8_t(kind==0?10:kind==1?5:3),kind<2};
        },[&](Canvas c,std::size_t n,Rect p) {
            c.fill(p.x,p.y,p.width,p.height,13);
            c.text(h,{std::uint8_t(n)},p.x+p.width+2,p.y,0x3d);
        },[&](Canvas c,const auto& project) {
            if (!legend_) legend_=level.map_legend();
            c.text(h,legend_->title,96,28,0x3d);
            for (const auto& place:legend_->places) if (const auto p=project({int(place.x),int(place.y)})) {
                c.fill(p->x,p->y,p->width,p->height,13);
                c.text(h,place.name,p->x+4,p->y,0x3d);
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
            c.fill(c.box.x,c.box.y,c.box.width,c.box.height,color);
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
        if (!vortex::blitIndexed(h.compass,{heading-w/2,0,w,rows},c.pixels.data(),w,rows,w,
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
    const auto offset=vortex::math::scaleDirection16(20,direction.dx,direction.dy);
    const int sin=int(offset.y),cos=int(offset.x);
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
            c.fill(30+48*i,168-steps,4,steps+1,h.gauge_colors[steps>>3]);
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
    const int phase=(ticks>>4)&15;
    const bool healthy=status==InstrumentStatus::healthy;
    const int sin=direction.dy,cos=direction.dx;
    // A9C2h draws two 42-pixel radii about (160,51). Contact crosses reach row 53.
    const Rect bounds{160-42,51-42,2*42+1,53-(51-42)+1};
    set(radarFace,bounds,254,{std::min(phase,10),cos,sin,healthy},[&](Canvas c){
        c.piece(h.bank.pieces[3],121,12);
        if (phase<10) c.piece(h.bank.pieces[76+phase],121,12);
        if (healthy) {
            const auto radius=vortex::math::scaleDirection16(42,sin<0?-cos:cos,std::abs(sin));
            const int a=int(radius.y),b=int(radius.x);
            c.line(160-b,51-a,160,51,2,vortex::VerticalEndpoint::ExcludeBottom);
            c.line(160+(b<0?-a:a),51-std::abs(b),160,51,2,vortex::VerticalEndpoint::ExcludeBottom);
        }
    });
    radarPoints_.clear();
    for (const auto& entity:level.instances().entities) {
        if ((entity.dispatch()&7)>=4 || (entity.flags()&1)) continue;
        const int x=entity.x()-int(pose.x),y=entity.y()-int(pose.y);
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
        const int halfSize=0x5b0000/t.depth;
        drawContact(aimCandidate,h,{t.column,halfSize,t.friendly},state.sceneRowOffset,identify);
        if (halfSize<=2 || halfSize+7>=82) offset=state.sceneRowOffset;
    } else hide(aimCandidate);
    for (unsigned i=0;i<4;++i) {
        // The last acquired slot is painted first at A85Ch.
        const unsigned index=multiple && sight ? sight->recentSlot(i) : i;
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
    layers_.repaint(320,240,palette,background,layer);
}

bool HudInstruments::update(const HudResources& h,const Level& level,CameraPose pose,ColumnRay direction,
                            unsigned stridePhase,std::uint64_t ticks,const HudReadouts& state,
                            const std::array<std::uint32_t,256>& palette,
                            const std::vector<std::uint32_t>& background,std::vector<std::uint32_t>& layer) {
    const bool large=state.mode==HudMode::automap;
    const auto light=state.shades ? level.ambient_light(pose.x>>16,pose.y>>16) : 0;
    const auto next=first_person_weapon(h,state,light);
    layers_.setPieces(next,{&h.bank.pieces[h.frame_piece],h.frame_x,h.frame_y});
    const bool blink=(ticks&32)!=0; // 61BEh adds four per IRQ to the eight-bit counter.
    const auto sample=clock_.periods(ticks,4,true);
    if (!state.playback) standalone_.advance(h,state,sample.elapsed,level,pose,
                                            unsigned(std::min<std::uint64_t>(32,sample.steps)));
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
            const int extent=Canvas::textRun(h,lastMessage_).height(8,5);
            set(message,{28,2,280,std::min(178,extent)},0,{},[&](Canvas c){c.text(h,lastMessage_,28,2,int(lastInk_));});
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
            const int width=Canvas::textRun(h,label).width();
            set(slot,{x,y,width,5},-1,{minutes,seconds},[&](Canvas c){c.text(h,label,x,y);});
        };
        text(timerTitle,250,196,h.countdownLabel,0,0);
        auto digits=h.countdownTime;
        const auto minutes=(*timer)[0],seconds=(*timer)[1];
        vortex::visitDigits(minutes,2,[&](unsigned i,unsigned digit){digits.at(i)=std::uint8_t(26+digit);});
        vortex::visitDigits(seconds,2,[&](unsigned i,unsigned digit){digits.at(3+i)=std::uint8_t(26+digit);});
        text(timerValue,260,205,digits,minutes,seconds);
    } else { hide(timerTitle); hide(timerValue); }
    drawPortrait(h,state,sample.elapsed);
    if (state.cursor) {
        const int x=(*state.cursor)[0],y=(*state.cursor)[1];
        const auto hit=vortex::input::firstRegion(*state.cursor,h.cursor_regions);
        if (hit) {
            const auto icon=h.cursor_regions[*hit].cursor;
            set(cursor,{x-7,y-7,16,16},0,{int(icon)},[&](Canvas c){c.image(h.cursors[icon].data(),16,16,x-7,y-7,0);});
        } else hide(cursor);
    } else hide(cursor);

    repaint(palette,background,layer);
    return next[2].piece==&h.bank.pieces[29];
}
}
