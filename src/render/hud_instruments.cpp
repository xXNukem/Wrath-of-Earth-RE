#include "render/hud_canvas.h"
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

template<class Draw>
void HudInstruments::set(Slot slot,Rect box,int key,std::initializer_list<int> signature,Draw draw) {
    auto& p=patches_[slot];
    const auto old=p.box;
    const bool same=box.x==old.x && box.y==old.y && box.width==old.width && box.height==old.height;
    if (same && std::equal(signature.begin(),signature.end(),p.signature.begin(),p.signature.end())) return;
    if (!same && old.width) dirty_.push_back(old);
    p.box=box;
    p.key=key;
    p.signature.assign(signature);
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
    heights_={1,1,2,1,1,1};
    firstUpdate_=true;
    lastTicks_=0;
    lastMode_.reset();
    panelPhase_={7,7};
    panelInterval_={};
    compassDrift_=0;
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
    if (mapRevision_!=state.explorationRevision) {
        hide(map);
        mapRevision_=state.explorationRevision;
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

void HudInstruments::advancePanels(const HudResources& h,HudMode modeValue,std::uint64_t elapsed) {

    if (modeValue!=lastMode_) {
        for (int i=0;i<2;++i)
            panelPhase_[i]=(modeValue==(i?HudMode::automap:HudMode::search)?h.panelOpen:h.panelClose).at(panelPhase_[i]);
        lastMode_=modeValue;
    }
    if (panelInterval_.advance(elapsed,20))
        for (auto& phase:panelPhase_) phase=h.panelNext.at(phase);
    const int panelIds[]={1,4,5,6,9,10,11,12,13,14,15,54,61};
    for (unsigned i=0;i<std::size(panelIds);++i) {
        const auto phase=panelPhase_[i!=0];
        const auto slot=Slot(transition+i);
        if (!phase || phase>=7) {hide(slot); continue;}
        auto p=h.panels[panelIds[i]];
        p.halfHeight>>=h.panelShift.at(phase);
        p.shaded=true;
        set(slot,panelBounds(p),0,{int(phase)},[&](Canvas c){c.panel(p);});
    }
}

void HudInstruments::drawGauges(const HudResources& h,const Level& level,CameraPose pose,const HudReadouts& state,bool blink,int steps) {
    std::array<std::optional<std::uint16_t>,6> values{state.selectedCharge,{}, {},
                                                       state.powerA61E,state.suitA610,state.vitality98DA};
    if ((pose.x>>16)<128 && (pose.y>>16)<128) {
        const auto cell=level.attribute(pose.x>>16,pose.y>>16,5);
        values[1]=(cell&0xf0)<<8;
        values[2]=(cell&15)<<12;
    }
    for (unsigned i=0;i<values.size();++i) {
        const auto slot=Slot(gauge0+i);
        if (state.controllerOffline) values[i]=0;
        if (!values[i]) { hide(slot); continue; }
        const int goal=1+(*values[i]>>11);
        int& height=heights_[i];
        height+=std::clamp(goal-height,-steps,steps);
        int color=h.gauge_colors[height>>3];
        if (!state.controllerOffline && i==1) color=h.cell_high_colors[height>>1];
        if (!state.controllerOffline && i==2) color=h.cell_low_colors[height>>3];
        if (color==14 && !blink) color=255;
        set(slot,{h.gauge_x[i],h.gauge_bottom-height+1,4,height},0,{color},[&](Canvas c){
            std::fill(c.pixels.begin(),c.pixels.end(),color);
        });
    }
}

void HudInstruments::drawSearch(const HudResources& h,CameraPose pose,unsigned stridePhase,const HudReadouts& state,int steps) {
    if (state.compassStatus==InstrumentStatus::healthy) compassDrift_=0;
    if (state.compassStatus==InstrumentStatus::impaired && steps) {
        if (!state.randomByte) throw std::logic_error("Damaged compass requires DOS random source");
        const auto v=state.randomByte();
        compassDrift_=(compassDrift_+(v>0 && v<128)-(v>=128))&127;
    }
    const int heading=((pose.heading>>5)+compassDrift_)&127;
    if (state.compassStatus==InstrumentStatus::offline) hide(compass);
    else set(compass,{137,64,47,12},0,{heading},[&](Canvas c){
        for (int i=0;i<h.compass_columns;++i) {
            const auto& column=h.compass[(heading+128-23+i)%128];
            for (int j=0;j<12;++j) c.dot(h.compass_right-i,h.compass_bottom-j,column[j]);
        }
    });
    const int phase=(stridePhase>>14)&3;
    if (state.strideStatus!=InstrumentStatus::healthy) hide(stride);
    else set(stride,{130,80,61,21},0,{phase},[&](Canvas c){
        c.line(132,80,132,100,3);
        c.line(188,80,188,100,3);
        for (int y=0;y<21;++y) if (((phase+y)&3)==0) {
            c.line(130,80+y,131,80+y,3);
            c.line(189,80+y,190,80+y,3);
        }
    });
    const auto t=state.contact;
    if (t && t->halfSize>2 && t->halfSize<=81 && unsigned(t->center)<256) {
        const int k=t->halfSize, x=t->center+32;
        const int left=std::max(x-k,16),right=std::min(x+k,304);
        const int offset=state.sceneRowOffset;
        const int labelY=83-k+offset, labelX=std::max(t->center-k,-16)+32;
        set(contact,{left,std::max(0,labelY),std::min(320,std::max(right+1,labelX+45))-left,
                     91+k+offset-std::max(0,labelY)},0,{x,k,t->friendly},[&](Canvas c){
            c.line(left,89-k+offset,right,89-k+offset,5);
            c.line(left,90+k+offset,right,90+k+offset,5);
            for (int side:{x-k,x+k}) if (side>=16 && side<=304)
                c.line(side,89-k+offset,side,90+k+offset,5);
            if (k+7<82) c.text(h,t->friendly?h.friendlyLabel:h.hostileLabel,labelX,labelY);
        });
    } else hide(contact);
}

void HudInstruments::drawAutomap(const HudResources& h,CameraPose pose,ColumnRay direction,const HudReadouts& state) {
    auto number=[&](Slot slot,unsigned panel,int y,unsigned value,const Bytes& label){
        set(slot,panelBounds(h.panels[panel]),0,{int(value)},[&](Canvas c){
            c.panel(h.panels[panel]); c.text(h,decimal(label,value,4),44,y);
        });
    };
    number(coordinateX,5,39,state.coordinateXStatus==InstrumentStatus::offline?0:pose.x>>10,h.xLabel);
    number(coordinateY,6,53,state.coordinateYStatus==InstrumentStatus::offline?0:pose.y>>10,h.yLabel);
    const int sin=vortex::math::fixedFloor<65536>(std::int64_t(direction.dy)*20);
    const int cos=vortex::math::fixedFloor<65536>(std::int64_t(direction.dx)*20);
    set(needle,{236,68,50,62},254,{sin,cos,int(state.needleStatus)},[&](Canvas c){
        c.piece(h.bank.pieces[4],241,68);
        if (state.needleStatus==InstrumentStatus::healthy) c.line(260+cos,100-sin,260+vortex::math::fixedFloor<2>(-cos),
               100+vortex::math::fixedFloor<2>(sin),2,vortex::VerticalEndpoint::ExcludeBottom);
    });
    set(mapButtons,{31,63,63,103},254,{},[&](Canvas c){
        const int ids[]={24,25,26,23,27};
        const int x[]={36,56,76,56,56},y[]={128,128,128,107,148};
        for (int i=0;i<5;++i) {c.panel(h.panels[9+i]); c.piece(h.bank.pieces[ids[i]],x[i],y[i]);}
        const int panels[]={14,15,54},lines[]={95,81,67},starts[]={56,57,56};
        for (int i=0;i<3;++i) {
            c.panel(h.panels[panels[i]]);
            c.text(h,h.mapCommands[2*i],52,lines[i],0x3d);
            c.text(h,h.mapCommands[2*i+1],starts[i],lines[i]);
        }
    });
    const int value=state.scanRadius?int(*state.scanRadius):-1;
    set(radius,panelBounds(h.panels[61]),0,{value},[&](Canvas c){
        c.panel(h.panels[61]);
        auto label=h.radiusLabel;
        if (state.scanRadius) label=decimal(label,*state.scanRadius,1);
        else label.pop_back();
        c.text(h,label,236,39);
    });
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

void HudInstruments::update(const HudResources& h,const Level& level,CameraPose pose,ColumnRay direction,
                            unsigned stridePhase,std::uint64_t ticks,const HudReadouts& state,
                            const std::array<std::uint32_t,256>& palette,
                            const std::vector<std::uint32_t>& background,std::vector<std::uint32_t>& layer) {
    const bool large=state.mode==HudMode::automap;
    const bool blink=(ticks&32)!=0; // 61BEh adds four per IRQ to the eight-bit counter.
    const auto elapsed=ticks>=lastTicks_?ticks-lastTicks_:0;
    const int steps=std::min<std::uint64_t>(32,(firstUpdate_?1:0)+ticks/4-std::min(ticks,lastTicks_)/4);
    firstUpdate_=false;
    lastTicks_=ticks;
    advancePanels(h,state.mode,elapsed);
    set(mode,{0,13,28,5},0,{},[&](Canvas c){c.text(h,h.modeLabel,0,13);});
    if (state.controllerOffline || state.compact) hide(modeName);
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

    drawGauges(h,level,pose,state,blink,steps);

    if (state.compact && !state.controllerOffline) {
        const auto& icon=h.bank.pieces.at(32+unsigned(state.mode));
        set(compactIcon,{12,2,int(icon.width),int(icon.height)},254,{int(state.mode)},
            [&](Canvas c){c.piece(icon,12,2);});
        for (int slot=transition;slot<map;++slot) hide(Slot(slot));
    } else hide(compactIcon);
    if ((!large && state.mode!=HudMode::search) || panelPhase_[int(large)] || state.controllerOffline || state.compact) {
        for (int slot=map;slot<=radius;++slot) hide(Slot(slot));
    } else {
        drawMap(h,level,pose,state,blink);
        if (!large) {
            drawSearch(h,pose,stridePhase,state,steps);
            for (auto slot:{coordinateX,coordinateY,needle,mapButtons,radius}) hide(slot);
        } else {
            for (auto slot:{compass,stride,contact}) hide(slot);
            drawAutomap(h,pose,direction,state);
        }
    }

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
}
}
