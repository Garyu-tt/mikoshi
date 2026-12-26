// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <exoui/widgets.hpp>
#include "regions.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reborn {
enum class Bus { Motor, Sensory };
struct Port { std::string id, label; };
struct Link { Bus bus; std::string port; };
struct NervousGraph {
    std::optional<Bus> armed;
    std::vector<Link> links;
    std::string error;
    std::array<std::vector<Port>,3> ports;
    NervousGraph() {
        auto add=[&](std::size_t device,std::string prefix,std::initializer_list<const char*> names){
            for(auto name:names)ports[device].push_back({prefix+name,name});
        };
        add(0,"key.",{"Esc","1","2","3","4","5","6","7","8","9","0","Back",
            "Tab","Q","W","E","R","T","Y","U","I","O","P","Enter",
            "Caps","A","S","D","F","G","H","J","K","L",
            "Shift","Z","X","C","V","B","N","M",",",".","/",
            "Ctrl","Alt","Space","Left","Down","Up","Right"});
        add(1,"mouse.",{"LMB","MMB","RMB","Wheel +","Wheel -","X+","X-","Y+","Y-"});
        add(2,"pad.",{"LT","RT","LB","RB","D↑","D←","D↓","D→","Y","X","A","B",
            "L↑","L←","L↓","L→","R↑","R←","R↓","R→","L3","R3","Start","Back"});
    }
    bool exists(const std::string& id)const {
        for(const auto& dev:ports)for(const auto& p:dev)if(p.id==id)return true;
        return false;
    }
    bool connected(Bus b,const std::string& id)const {
        return std::any_of(links.begin(),links.end(),[&](const Link& l){return l.bus==b&&l.port==id;});
    }
    bool toggle(Bus b,const std::string& id){
        if(!exists(id))return false;
        auto it=std::find_if(links.begin(),links.end(),[&](const Link& l){return l.bus==b&&l.port==id;});
        if(it==links.end())links.push_back({b,id});else links.erase(it);
        return true;
    }
    void activate(const std::string& id){
        if(!armed){error="Select a spinal Motor or Sensory socket first.";return;}
        toggle(*armed,id);error.clear();
    }
};

// Application graph state, rendered using ordinary ExoUI controls and scene lines.
struct NervousEditor {
    NervousGraph graph;
    RegionGraph regions;
    struct RegionTarget {std::uint32_t id;exoui::Rect in,out;};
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
        if(!viewport.contains({x,y}))return false;
        for(auto& t:regionTargets)if(contains(t.out,x,y+offset)){regionDrag=t.id;regions.armed=t.id;dragPoint={x,y};return true;}
        for(std::size_t i=0;i<sockets.size();++i)if(contains(sockets[i],x,y+offset)){
            dragging=i==0?Bus::Motor:Bus::Sensory;graph.armed=dragging;dragPoint={x,y};return true;
        }
        return false;
    }
    bool moveDrag(float x,float y){if(!dragging&&!regionDrag)return false;dragPoint={x,y};return true;}
    bool endDrag(float x,float y){
        if(regionDrag){if(viewport.contains({x,y}))for(auto& t:regionTargets)if(contains(t.in,x,y+offset)){regions.connect(*regionDrag,t.id);regions.armed.reset();break;}regionDrag.reset();return true;}
        if(!dragging)return false;
        if(viewport.contains({x,y}))for(const auto& t:targets)if(contains(t.rect,x,y+offset)){
            graph.toggle(*dragging,t.port);graph.error.clear();break;
        }
        dragging.reset();return true;
    }
    void cancelDrag(){dragging.reset();regionDrag.reset();}
    void compose(exoui::Surface& s,const exoui::Theme& p,exoui::Rect rect) {
        viewport=rect;targets.clear();regionTargets.clear();offset=s.scrollOffset("nervous.graph");
        const float left=rect.x+16,top=rect.y+12,w=std::max(0.f,rect.w-32);
        const float keyboardWidth=w, keyGap=3, keyH=30;
        const bool two=w>=600;
        const float cardW=two?(w-14)/2:w;
        const std::size_t columns=two?2:1;
        const float regionY=top+72, regionH=256, rowPitch=270;
        const float projectionY=regionY+float((regions.regions.size()+columns-1)/columns)*rowPitch+12;
        const float socketY=projectionY+47+float(regions.projections.size())*82;
        const float keyboardY=socketY+18;
        const float peripheralsY=keyboardY+238;
        const float gamepadY=two?peripheralsY:peripheralsY+182;
        const float contentHeight=gamepadY-rect.y+278;
        s.beginScroll("nervous.graph",rect,contentHeight);
        s.text({left,top,w,28},"Nervous system",p.typography(22,600));
        s.text({left,top+30,std::max(0.f,w-140),20},"Blueprint | "+std::to_string(regions.total())+" neurons (target ~500k)",p.typography());
        if(!regions.error.empty())s.text({left,top+54,std::max(0.f,w-140),18},regions.error,p.typography(11));
        s.button("region.add",{left+std::max(0.f,w-136),top+28,std::min(w,136.f),30},"+ Brain region",[this]{regions.add();});
        for(std::size_t i=0;i<regions.regions.size();++i){
            auto& r=regions.regions[i];const auto id=r.id;const auto key=std::to_string(id);
            float x=left+float(i%columns)*(cardW+14),y=regionY+float(i/columns)*rowPitch;
            s.card({x,y,cardW,regionH},true,6);
            const float inner=std::max(0.f,cardW-24),half=std::max(0.f,(inner-6)/2);
            exoui::InputOptions nameOpt;nameOpt.maxLength=64;nameOpt.accessibleName="Region name";
            s.input("region.name."+key,{x+12,y+10,inner,29},r.name,[this,id](std::string v){if(auto* q=regions.find(id))q->name=v;},nameOpt);
            s.text({x+12,y+45,half,20},"Neurons",p.typography(12));
            s.text({x+18+half,y+45,half,20},"Internal synapses",p.typography(12));
            exoui::InputOptions numOpt;numOpt.maxLength=15;
            s.input("region.neurons."+key,{x+12,y+65,half,28},r.neuronText,[this,id](std::string v){regions.neurons(id,v);},numOpt);
            s.input("region.internal."+key,{x+18+half,y+65,half,28},r.internalText,[this,id](std::string v){regions.internal(id,v);},numOpt);
            s.button("region.topology."+key,{x+12,y+102,inner,28},std::string("Topology: ")+topologyNames[static_cast<unsigned>(r.topology)],[this,id]{if(auto* q=regions.find(id))q->topology=static_cast<Topology>((static_cast<unsigned>(q->topology)+1)%static_cast<unsigned>(Topology::Count));});
            exoui::Rect in{x+12,y+147,half,29},out{x+18+half,y+147,half,29};
            regionTargets.push_back({id,in,out});
            s.button("region.in."+key,in,"Input",[this,id]{if(regions.armed){regions.connect(*regions.armed,id);regions.armed.reset();}});
            exoui::ButtonOptions arm;arm.selected=regions.armed==id;
            s.button("region.out."+key,out,"Output",[this,id]{regions.armed=id;},arm);
            const float third=std::max(0.f,(inner-8)/3);
            s.button("region.up."+key,{x+12,y+184,third,26},"Up",[this,id]{regions.reorder(id,-1);});
            s.button("region.down."+key,{x+16+third,y+184,third,26},"Down",[this,id]{regions.reorder(id,1);});
            exoui::ButtonOptions del;del.enabled=!r.spinal;
            s.button("region.delete."+key,{x+20+2*third,y+184,third,26},r.spinal?"Spinal":"Remove",[this,id]{regions.erase(id);},del);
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
            float y=projectionY+34+float(i)*82;float q=std::max(0.f,(w-32)/3);
            s.card({left,y,w,76},true,5);
            s.text({left+10,y+5,w-20,24},regions.find(from)->name+" → "+regions.find(to)->name,p.typography(13,600));
            exoui::InputOptions opt;opt.maxLength=15;opt.accessibleName="Projection synapse count";
            s.input("projection.count."+key,{left+10,y+34,q,30},e.countText,[this,from,to](std::string v){regions.count(from,to,v);},opt);
            s.button("projection.kind."+key,{left+14+q,y+34,q,30},projectionNames[static_cast<unsigned>(e.kind)],[this,from,to]{regions.cycleKind(from,to);});
            s.button("projection.remove."+key,{left+18+2*q,y+34,q,30},"Remove",[this,from,to]{regions.remove(from,to);});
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
        card(left,keyboardY+16,keyboardWidth,212,"Virtual keyboard",0);
        const std::array<int,5> rowSizes{12,12,10,11,7};
        std::size_t k=0;
        for(std::size_t row=0;row<rowSizes.size();++row){
            float kw=std::max(0.f,(keyboardWidth-20-(12-1)*keyGap)/12);
            for(int j=0;j<rowSizes[row];++j)key(graph.ports[0][k++],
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
        // Wires terminate at device-card entry points; individual linked ports are highlighted.
        for(auto b:{Bus::Motor,Bus::Sensory}){
            auto r=sockets[b==Bus::Motor?0:1];
            const auto color=b==Bus::Motor?p.accent:p.mint;
            for(std::size_t d=0;d<graph.ports.size();++d){
                bool has=false;for(const auto& pt:graph.ports[d])if(graph.connected(b,pt.id)){has=true;break;}
                if(!has)continue;
                exoui::Point end=d==0?exoui::Point{left+6,keyboardY+28}:
                    d==1?exoui::Point{left+6,peripheralsY+12}:exoui::Point{padX+6,gamepadY+12};
                const float lane=left+(b==Bus::Motor?-6.f:-10.f);
                s.line({r.x+r.w/2,r.bottom()},{lane,r.bottom()+5},color,1.5);
                s.line({lane,r.bottom()+5},{lane,end.y},color,1.5);s.line({lane,end.y},end,color,1.5);
            }
        }
        s.text({left,gamepadY+240,w,22},!regions.error.empty()?regions.error:graph.error.empty()?
            "Drag or select a socket, then select any device control. Select again to disconnect.":graph.error,p.typography(12));
        for(auto& e:regions.projections){
            auto a=std::find_if(regionTargets.begin(),regionTargets.end(),[&](auto& t){return t.id==e.from;});
            auto b=std::find_if(regionTargets.begin(),regionTargets.end(),[&](auto& t){return t.id==e.to;});
            if(a!=regionTargets.end()&&b!=regionTargets.end()){
                // Route in the inter-card gutter, not across editable fields.
                const float rail=left-6;
                s.line({a->out.x+a->out.w/2,a->out.bottom()},{rail,a->out.bottom()},p.accent);
                s.line({rail,a->out.bottom()},{rail,b->in.y},p.accent);
                s.line({rail,b->in.y},{b->in.x+b->in.w/2,b->in.y},p.accent);
            }
        }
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
