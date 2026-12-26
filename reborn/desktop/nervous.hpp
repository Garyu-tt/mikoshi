// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <exoui/widgets.hpp>
#include "regions.hpp"
#include "device_ports.hpp"
#include "blueprint.hpp"
#include "canvas.hpp"
#include <functional>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reborn {
// Application graph state, rendered using ordinary ExoUI controls and scene lines.
struct NervousEditor {
    NervousGraph graph;
    RegionGraph regions;
    struct RegionTarget {std::uint32_t id;exoui::Rect in,out,card;};
    using EdgeId=CanvasEdge;
    RegionCanvas canvas;
    bool canvasMode{};
    std::optional<EdgeId> traced;
    std::function<void()> onSave,onLoad;
    std::string fileStatus;
    bool connect(std::uint32_t from,std::uint32_t to){
        if(!regions.connect(from,to))return false;
        traced=EdgeId{from,to};return true;
    }
    void replaceBlueprint(std::string_view data){
        blueprint::decode(data,regions,graph);
        dragging.reset();regionDrag.reset();canvas.loaded();traced.reset();
    }
    // Route through the outer left gutter and bottom gaps, never over controls.
    static std::vector<exoui::Point> route(const RegionTarget& a,const RegionTarget& b,float lane){
        const float ax=a.card.right()+4, ay=a.out.y+a.out.h/2, agap=a.card.bottom()+5;
        const float bx=b.card.x-4, by=b.in.y+b.in.h/2, bgap=b.card.bottom()+5;
        if(a.card.y==b.card.y&&a.card.x<b.card.x)return {{a.out.right(),ay},{ax,ay},{bx,by},{b.in.x,by}};
        return {{a.out.right(),ay},{ax,ay},{ax,agap},{lane,agap},{lane,bgap},{bx,bgap},{bx,by},{b.in.x,by}};
    }
    std::vector<RegionTarget> regionTargets;
    std::optional<std::uint32_t> regionDrag;
    struct Target { exoui::Rect rect; std::string port; };
    std::vector<Target> targets;
    std::array<exoui::Rect,2> sockets{};
    exoui::Rect viewport{};
    float offset{};
    std::optional<Bus> dragging;
    exoui::Point dragPoint{};
    bool contains(const exoui::Rect& r,float x,float y)const{return r.contains({x,y});}
    bool beginDrag(float x,float y) {
        if(canvasMode)return canvas.begin(regions,traced,x,y);
        if(!viewport.contains({x,y})||x>=viewport.right()-8)return false;
        for(auto& t:regionTargets)if(contains(t.out,x,y+offset)){regionDrag=t.id;regions.armed=t.id;dragPoint={x,y};return true;}
        for(std::size_t i=0;i<sockets.size();++i)if(contains(sockets[i],x,y+offset)){
            dragging=i==0?Bus::Motor:Bus::Sensory;graph.armed=dragging;dragPoint={x,y};return true;
        }
        return false;
    }
    bool moveDrag(float x,float y){if(canvasMode)return canvas.move(regions,x,y);if(!dragging&&!regionDrag)return false;dragPoint={x,y};return true;}
    bool endDrag(float x,float y){
        if(canvasMode)return canvas.end(regions,x,y,[this](auto a,auto b){return connect(a,b);});
        if(regionDrag){if(viewport.contains({x,y}))for(auto& t:regionTargets)if(contains(t.in,x,y+offset)){connect(*regionDrag,t.id);regions.armed.reset();break;}regionDrag.reset();return true;}
        if(!dragging)return false;
        if(viewport.contains({x,y}))for(const auto& t:targets)if(contains(t.rect,x,y+offset)){
            graph.toggle(*dragging,t.port);graph.error.clear();break;
        }
        dragging.reset();return true;
    }
    bool activeDrag()const{return dragging||regionDrag||canvas.drag!=RegionCanvas::Drag::None;}
    bool wheel(float x,float y,int delta){return canvasMode&&canvas.wheel(regions,x,y,delta);}
    void cancelDrag(){dragging.reset();regionDrag.reset();canvas.cancel(regions);}
    void toggleCanvas(){cancelDrag();regions.armed.reset();graph.armed.reset();canvasMode=!canvasMode;}
    void compose(exoui::Surface& s,const exoui::Theme& p,exoui::Rect rect) {
        targets.clear();regionTargets.clear();
        const float left=rect.x+16,w=std::max(0.f,rect.w-44);
        // The file controls and accepted-value/error indicators stay visible
        // while scrolling through large graphs.
        const float header=std::min(112.f,rect.h);
        s.pushClip(rect);
        s.text({left,rect.y+8,w,28},"Nervous system",p.typography(22,600));
        const float bw=std::max(0.f,(w-18)/4);
        s.button("region.add",{left,rect.y+39,bw,28},"+ Region",[this]{if(auto id=regions.add();id&&canvasMode)canvas.select(regions,traced,*id,true);});
        exoui::ButtonOptions saveOpt;saveOpt.enabled=bool(onSave);
        exoui::ButtonOptions loadOpt;loadOpt.enabled=bool(onLoad);
        s.button("blueprint.save",{left+bw+6,rect.y+39,bw,28},"Save blueprint",[this]{if(onSave)onSave();},saveOpt);
        s.button("blueprint.load",{left+2*(bw+6),rect.y+39,bw,28},"Load blueprint",[this]{if(onLoad)onLoad();},loadOpt);
        s.button("canvas.toggle",{left+3*(bw+6),rect.y+39,bw,28},canvasMode?"Card list":"Canvas",[this]{toggleCanvas();});
        s.text({left,rect.y+71,w,18},"Blueprint | "+std::to_string(regions.total())+" neurons (target ~500k)",p.typography(12));
        s.text({left,rect.y+90,w,18},!regions.error.empty()?regions.error:!graph.error.empty()?graph.error:!fileStatus.empty()?fileStatus:"Select or drag Output to Input; scroll while selected.",p.typography(11));
        s.popClip();
        rect={rect.x,rect.y+header,rect.w,std::max(0.f,rect.h-header)};
        viewport=rect;
        if(canvasMode){canvas.compose(s,p,rect,regions,traced);return;}
        const float top=rect.y+12;
        const float keyboardWidth=w, keyGap=3, keyH=30;
        const bool two=w>=600;
        const float cardW=two?(w-14)/2:w;
        const std::size_t columns=two?2:1;
        const float regionY=top, regionH=256, rowPitch=270;
        const float projectionY=regionY+float((regions.regions.size()+columns-1)/columns)*rowPitch+12;
        const float socketY=projectionY+47+float(regions.projections.size())*82;
        const float keyboardY=socketY+18;
        const unsigned keyColumns=static_cast<unsigned>(std::clamp((keyboardWidth-20)/32.f,1.f,12.f));
        const unsigned keyRows=keyColumns==12?5:static_cast<unsigned>((graph.ports[0].size()+keyColumns-1)/keyColumns);
        const float keyboardHeight=54+float(keyRows)*33;
        const float peripheralsY=keyboardY+keyboardHeight+32;
        const float gamepadY=two?peripheralsY:peripheralsY+182;
        const float contentHeight=gamepadY-rect.y+278;
        s.beginScroll("nervous.graph",rect,contentHeight);
        // beginScroll clamps the offset after a resize/load/deletion.
        offset=s.scrollOffset("nervous.graph");
        for(std::size_t i=0;i<regions.regions.size();++i){
            auto& r=regions.regions[i];const auto id=r.id;const auto key=std::to_string(id);
            float x=left+float(i%columns)*(cardW+14),y=regionY+float(i/columns)*rowPitch;
            s.card({x,y,cardW,regionH},true,6);
            const float inner=std::max(0.f,cardW-24),half=std::max(0.f,(inner-6)/2);
            exoui::InputOptions nameOpt;nameOpt.maxLength=64;nameOpt.accessibleName="Region name";
            s.input("region.name."+key,{x+12,y+10,inner,29},r.name,[this,id](std::string v){if(auto* q=regions.find(id))q->name=v;},nameOpt);
            s.text({x+12,y+45,half,20},RegionGraph::number(r.neuronText)==r.neurons?"Neurons":"Neurons !",p.typography(12));
            s.text({x+18+half,y+45,half,20},RegionGraph::number(r.internalText)==r.internal?"Internal synapses":"Internal synapses !",p.typography(12));
            exoui::InputOptions numOpt;numOpt.maxLength=15;
            s.input("region.neurons."+key,{x+12,y+65,half,28},r.neuronText,[this,id](std::string v){regions.neurons(id,v);},numOpt);
            s.input("region.internal."+key,{x+18+half,y+65,half,28},r.internalText,[this,id](std::string v){regions.internal(id,v);},numOpt);
            s.button("region.topology."+key,{x+12,y+102,inner,28},std::string("Topology: ")+topologyNames[static_cast<unsigned>(r.topology)],[this,id]{if(auto* q=regions.find(id))q->topology=static_cast<Topology>((static_cast<unsigned>(q->topology)+1)%static_cast<unsigned>(Topology::Count));});
            exoui::Rect in{x+12,y+147,half,29},out{x+18+half,y+147,half,29};
            regionTargets.push_back({id,in,out,{x,y,cardW,regionH}});
            s.button("region.in."+key,in,"Input",[this,id]{if(regions.armed){connect(*regions.armed,id);regions.armed.reset();}canvas.selected=id;});
            exoui::ButtonOptions arm;arm.selected=regions.armed==id;
            s.button("region.out."+key,out,"Output",[this,id]{regions.armed=id;},arm);
            const float third=std::max(0.f,(inner-8)/3);
            s.button("region.up."+key,{x+12,y+184,third,26},"Up",[this,id]{regions.reorder(id,-1);});
            s.button("region.down."+key,{x+16+third,y+184,third,26},"Down",[this,id]{regions.reorder(id,1);});
            exoui::ButtonOptions del;del.enabled=!r.spinal;
            s.button("region.delete."+key,{x+20+2*third,y+184,third,26},r.spinal?"Spinal":"Remove",[this,id]{regions.erase(id);if(traced&&(traced->first==id||traced->second==id))traced.reset();},del);
            if(r.spinal){
                sockets={exoui::Rect{x+12,y+218,half,26},exoui::Rect{x+18+half,y+218,half,26}};
                for(std::size_t j=0;j<2;++j){
                    auto b=j==0?Bus::Motor:Bus::Sensory;
                    exoui::ButtonOptions opt;opt.selected=graph.armed==b;
                    s.button(j==0?"spinal.motor":"spinal.sensory",sockets[j],
                        j==0?"Motor out":"Sensory in",[this,b]{graph.armed=b;graph.error.clear();},opt);
                }
            }
        }
        s.text({left,projectionY,w,28},"Projections | "+std::to_string(regions.projections.size()),p.typography(16,600));
        for(std::size_t i=0;i<regions.projections.size();++i){
            auto& e=regions.projections[i];auto from=e.from,to=e.to;auto key=std::to_string(from)+"."+std::to_string(to);
            float y=projectionY+34+float(i)*82;float q=std::max(0.f,(w-32)/4);
            s.card({left,y,w,76},true,5);
            s.text({left+10,y+5,w-20,24},regions.find(from)->name+" → "+regions.find(to)->name+(RegionGraph::number(e.countText)==e.synapses?"":"  !"),p.typography(13,600));
            exoui::InputOptions opt;opt.maxLength=15;opt.accessibleName="Projection synapse count";
            s.input("projection.count."+key,{left+10,y+34,q,30},e.countText,[this,from,to](std::string v){regions.count(from,to,v);},opt);
            s.button("projection.kind."+key,{left+14+q,y+34,q,30},projectionNames[static_cast<unsigned>(e.kind)],[this,from,to]{regions.cycleKind(from,to);});
            exoui::ButtonOptions traceOpt;traceOpt.selected=traced==EdgeId{from,to};
            s.button("projection.trace."+key,{left+18+2*q,y+34,q,30},"Trace",[this,from,to]{EdgeId e{from,to};if(traced==e)traced.reset();else traced=e;},traceOpt);
            s.button("projection.remove."+key,{left+22+3*q,y+34,q,30},"Remove",[this,from,to]{regions.remove(from,to);if(traced==EdgeId{from,to})traced.reset();});
        }
        s.text({left,socketY-5,w,21},"Spinal interface | virtual devices",p.typography(15,600));
        auto key=[&](const Port& port,exoui::Rect r){
            bool motor=graph.connected(Bus::Motor,port.id),sensory=graph.connected(Bus::Sensory,port.id);
            exoui::ButtonOptions opt;opt.selected=motor||sensory;opt.textSize=10;
            opt.accessibleName=port.id+(motor?" motor connected":"")+(sensory?" sensory connected":"");
            s.button("port."+port.id,r,port.label,[this,id=port.id]{graph.activate(id);},opt);
            if(motor)s.rect({r.x,r.y+r.h-3,r.w/2,3},p.accent);
            if(sensory)s.rect({r.x+r.w/2,r.y+r.h-3,r.w/2,3},p.mint);
            targets.push_back({r,port.id});
        };
        auto linkCount=[&](std::size_t dev){
            std::size_t n{};for(const auto& port:graph.ports[dev])for(auto b:{Bus::Motor,Bus::Sensory})
                if(graph.connected(b,port.id))++n;
            return n;
        };
        auto card=[&](float x,float y,float width,float height,const char* name,std::size_t dev){
            s.card({x,y,width,height},true,6);
            s.text({x+10,y+8,width-20,24},std::string(name)+" | "+std::to_string(linkCount(dev))+" links",p.typography(15,600));
        };
        card(left,keyboardY+16,keyboardWidth,keyboardHeight,"Virtual keyboard",0);
        const std::array<int,5> rowSizes{12,12,10,11,7};
        const float kw=std::max(0.f,(keyboardWidth-20-float(keyColumns-1)*keyGap)/float(keyColumns));
        std::size_t k=0;
        for(unsigned row=0;row<keyRows;++row){
            const unsigned cols=keyColumns==12?static_cast<unsigned>(rowSizes[row]):keyColumns;
            for(unsigned j=0;j<cols&&k<graph.ports[0].size();++j)key(graph.ports[0][k++],
                {left+10+float(j)*(kw+keyGap),keyboardY+54+float(row)*(keyH+3),kw,keyH});
        }
        card(left,peripheralsY,cardW,174,"Virtual mouse",1);
        for(std::size_t i=0;i<graph.ports[1].size();++i){
            float kw=std::max(0.f,(cardW-26)/3);
            key(graph.ports[1][i],{left+10+float(i%3)*(kw+3),peripheralsY+42+float(i/3)*37,kw,34});
        }
        const float padX=two?left+cardW+14:left;
        card(padX,gamepadY,cardW,232,"Virtual gamepad",2);
        for(std::size_t i=0;i<graph.ports[2].size();++i){
            float kw=std::max(0.f,(cardW-32)/6);
            key(graph.ports[2][i],{padX+10+float(i%6)*(kw+3),gamepadY+42+float(i/6)*37,kw,34});
        }
        // The projection list is authoritative; show only the selected
        // projection to keep dense graphs readable. Virtual device links
        // are color-coded per key instead of drawing 170 overlapping wires.
        if(traced){
            auto a=std::find_if(regionTargets.begin(),regionTargets.end(),[&](auto& t){return t.id==traced->first;});
            auto b=std::find_if(regionTargets.begin(),regionTargets.end(),[&](auto& t){return t.id==traced->second;});
            if(a!=regionTargets.end()&&b!=regionTargets.end()&&regions.edge(a->id,b->id)){
                const auto points=route(*a,*b,left-6);
                for(std::size_t i=1;i<points.size();++i)s.line(points[i-1],points[i],p.accent,1.5f);
            }
        }
        s.text({left,gamepadY+240,w,22},"Blue = motor | green = sensory. Select again to disconnect.",p.typography(12));
        s.endScroll();
        if(regionDrag){
            auto a=std::find_if(regionTargets.begin(),regionTargets.end(),[&](auto& t){return t.id==*regionDrag;});
            if(a!=regionTargets.end()){
                s.pushClip(rect);s.line({a->out.x+a->out.w/2,a->out.bottom()-offset},dragPoint,p.accent,2);s.popClip();
            }
        }
        if(dragging){
            auto r=sockets[*dragging==Bus::Motor?0:1];
            s.pushClip(rect);
            s.line({r.x+r.w/2,r.bottom()-offset},dragPoint,*dragging==Bus::Motor?p.accent:p.mint,2);
            s.popClip();
        }
    }
};
}
