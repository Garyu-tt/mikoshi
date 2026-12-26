// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <exoui/widgets.hpp>
#include "regions.hpp"
#include <cmath>
#include <functional>
#include <utility>

namespace reborn {
using CanvasEdge=std::pair<std::uint32_t,std::uint32_t>;

// Free-position overview; the existing scroll editor is still the detailed
// projection and virtual-device editor. Camera and positions are world DIPs,
// not physical pixels or viewport-relative coordinates.
struct RegionCanvas {
    struct Target{std::uint32_t id;exoui::Rect card,in,out;};
    enum class Drag{None,Move,Pan,Wire,Input};
    exoui::Rect viewport{};
    std::vector<Target> targets;
    std::optional<std::uint32_t> selected;
    Drag drag{Drag::None};
    std::uint32_t dragId{};
    exoui::Point down{},pointer{};
    CanvasPosition initial{};
    CanvasView initialView{};
    int wheelRemainder{};
    static float scale(const CanvasView& v){return float(v.zoom)/100.f;}
    exoui::Point center()const{return {viewport.x+viewport.w/2,viewport.y+viewport.h/2};}
    exoui::Point screen(const CanvasView& v,CanvasPosition p)const{
        auto c=center();auto z=scale(v);return {c.x+(p.x-v.x)*z,c.y+(p.y-v.y)*z};
    }
    static int bounded(float value,int limit){
        return static_cast<int>(std::round(std::clamp(value,-float(limit),float(limit))));
    }
    Target geometry(const RegionGraph& g,const Region& r)const{
        auto p=screen(g.view,r.position);auto z=scale(g.view);
        auto box=[&](float x,float y,float w,float h){return exoui::Rect{p.x+x*z,p.y+y*z,w*z,h*z};};
        return {r.id,box(0,0,CanvasView::cardWidth,CanvasView::cardHeight),box(7,76,90,28),box(123,76,90,28)};
    }
    const Target* hit(float x,float y)const{
        if(!viewport.contains({x,y}))return nullptr;
        for(auto it=targets.rbegin();it!=targets.rend();++it)
            if(it->card.contains({x,y}))return &*it;
        return nullptr;
    }
    void select(RegionGraph& g,std::optional<CanvasEdge>& trace,std::uint32_t id,bool recenter){
        auto* r=g.find(id);if(!r)return;
        selected=id;
        if(trace&&trace->first!=id&&trace->second!=id)trace.reset();
        if(recenter){
            g.view.x=r->position.x+CanvasView::cardWidth/2;
            g.view.y=r->position.y+CanvasView::cardHeight/2;
            g.view.zoom=std::max(70,g.view.zoom);
        }
    }
    void next(RegionGraph& g,std::optional<CanvasEdge>& trace,int dir){
        if(g.regions.empty())return;
        auto it=std::find_if(g.regions.begin(),g.regions.end(),[&](auto& r){return selected==r.id;});
        auto n=static_cast<int>(g.regions.size());
        auto i=it==g.regions.end()?(dir>0?-1:0):static_cast<int>(it-g.regions.begin());
        select(g,trace,g.regions[static_cast<std::size_t>((i+dir+n)%n)].id,true);
    }
    void fit(RegionGraph& g){
        if(g.regions.empty()||viewport.empty())return;
        int l=CanvasView::positionLimit,t=l,r=-l,b=-l;
        for(auto& q:g.regions){
            l=std::min(l,q.position.x);t=std::min(t,q.position.y);
            r=std::max(r,q.position.x+CanvasView::cardWidth);b=std::max(b,q.position.y+CanvasView::cardHeight);
        }
        g.view.x=(l+r)/2;g.view.y=(t+b)/2;
        float ratio=std::min(std::max(1.f,viewport.w-24)/(r-l),std::max(1.f,viewport.h-24)/(b-t));
        g.view.zoom=std::clamp(static_cast<int>(std::floor(ratio*100)),CanvasView::minZoom,100);
    }
    void zoom(RegionGraph& g,int direction,exoui::Point anchor){
        if(direction==0||drag!=Drag::None||viewport.empty())return;
        auto old=g.view.zoom;
        // Integer zoom percentages avoid drift in persisted state.
        int step=std::max(1,old/4);
        auto next=std::clamp(old+direction*step,CanvasView::minZoom,CanvasView::maxZoom);
        if(old==next)return;
        auto c=center();float factor=100.f/old-100.f/next;
        g.view.x=bounded(g.view.x+(anchor.x-c.x)*factor,CanvasView::centerLimit);
        g.view.y=bounded(g.view.y+(anchor.y-c.y)*factor,CanvasView::centerLimit);
        g.view.zoom=next;
    }
    bool wheel(RegionGraph& g,float x,float y,int delta){
        if(!viewport.contains({x,y}))return false;
        if(drag!=Drag::None)return true;
        wheelRemainder+=std::clamp(delta,-2400,2400);
        while(wheelRemainder>=120){zoom(g,1,{x,y});wheelRemainder-=120;}
        while(wheelRemainder<=-120){zoom(g,-1,{x,y});wheelRemainder+=120;}
        return true;
    }
    bool begin(RegionGraph& g,std::optional<CanvasEdge>& trace,float x,float y){
        if(!viewport.contains({x,y})||drag!=Drag::None)return false;
        down=pointer={x,y};initialView=g.view;
        if(auto* target=hit(x,y)){
            auto id=target->id;select(g,trace,id,false);dragId=id;
            auto* r=g.find(id);if(!r)return false;
            initial=r->position;
            if(g.view.zoom>=45&&target->out.contains({x,y})){drag=Drag::Wire;g.armed=id;}
            else if(g.view.zoom>=45&&target->in.contains({x,y}))drag=Drag::Input;
            else drag=Drag::Move;
        }else drag=Drag::Pan;
        return true;
    }
    bool move(RegionGraph& g,float x,float y){
        if(drag==Drag::None)return false;
        pointer={x,y};auto z=scale(initialView);
        float dx=(x-down.x)/z,dy=(y-down.y)/z;
        if(drag==Drag::Move){
            if(auto* r=g.find(dragId))r->position={bounded(initial.x+dx,CanvasView::positionLimit),bounded(initial.y+dy,CanvasView::positionLimit)};
        }else if(drag==Drag::Pan){
            g.view.x=bounded(initialView.x-dx,CanvasView::centerLimit);
            g.view.y=bounded(initialView.y-dy,CanvasView::centerLimit);
        }
        return true;
    }
    bool end(RegionGraph& g,float x,float y,const std::function<bool(std::uint32_t,std::uint32_t)>& connect){
        if(drag==Drag::None)return false;
        move(g,x,y);auto kind=drag;drag=Drag::None;
        auto* t=hit(x,y);
        if(g.view.zoom>=45&&t&&t->in.contains({x,y})&&g.armed&&
           (kind==Drag::Wire||(kind==Drag::Input&&t->id==dragId))){
            auto id=t->id;connect(*g.armed,id);g.armed.reset();selected=id;
            // Keep newly successful trace set by the shared editor callback.
        }
        return true;
    }
    void cancel(RegionGraph& g){
        if(drag==Drag::Move)if(auto* r=g.find(dragId))r->position=initial;
        if(drag==Drag::Pan)g.view=initialView;
        if(drag==Drag::Wire)g.armed.reset();
        drag=Drag::None;wheelRemainder=0;
    }
    void loaded(){drag=Drag::None;selected.reset();targets.clear();wheelRemainder=0;}
    void nextTrace(const RegionGraph& g,std::optional<CanvasEdge>& trace){
        if(!selected){trace.reset();return;}
        std::vector<CanvasEdge> incident;
        for(auto& e:g.projections)if(e.from==*selected||e.to==*selected)incident.emplace_back(e.from,e.to);
        if(incident.empty()){trace.reset();return;}
        auto it=trace?std::find(incident.begin(),incident.end(),*trace):incident.end();
        trace=it==incident.end()?incident.front():(++it==incident.end()?incident.front():*it);
    }
    void compose(exoui::Surface& s,const exoui::Theme& p,exoui::Rect rect,RegionGraph& g,std::optional<CanvasEdge>& trace){
        if(selected&&!g.find(*selected))selected.reset();
        if(!selected&&!g.regions.empty())selected=g.regions.front().id;
        if(trace&&!g.edge(trace->first,trace->second))trace.reset();
        const float x=rect.x+12,y=rect.y+8,w=std::max(0.f,rect.w-24);
        const unsigned columns=w>=420?6:3;
        const float bw=std::max(0.f,(w-float(columns-1)*4)/float(columns));
        const float rows=columns==6?1.f:2.f;
        s.pushClip(rect);
        auto button=[&](unsigned i,const char* id,const char* label,std::function<void()> action){
            s.button(id,{x+float(i%columns)*(bw+4),y+float(i/columns)*30,bw,26},label,std::move(action));
        };
        button(0,"canvas.zoom.out","Zoom −",[this,&g]{zoom(g,-1,center());});
        button(1,"canvas.zoom.in","Zoom +",[this,&g]{zoom(g,1,center());});
        button(2,"canvas.fit","Fit",[this,&g]{fit(g);});
        button(3,"canvas.prev","Prev",[this,&g,&trace]{next(g,trace,-1);});
        button(4,"canvas.next","Next",[this,&g,&trace]{next(g,trace,1);});
        button(5,"canvas.trace","Trace",[this,&g,&trace]{nextTrace(g,trace);});
        float top=y+rows*30;
        std::string info=std::to_string(g.view.zoom)+"% | "+std::to_string(g.regions.size())+" regions | Drag card / background; wheel zoom";
        s.text({x,top,w,20},info,p.typography(11));
        std::string detail="Select a region; Trace cycles its projections.";
        if(selected)detail="Region #"+std::to_string(*selected);
        if(trace)detail+=" | Trace #"+std::to_string(trace->first)+" → #"+std::to_string(trace->second);
        s.text({x,top+20,w,20},detail,p.typography(12));
        // Selected-card inspector remains usable while zoomed far out.
        if(auto* r=selected?g.find(*selected):nullptr){
            auto id=r->id;auto key=std::to_string(id);float half=std::max(0.f,(w-6)/2);
            exoui::InputOptions nameOpt;nameOpt.maxLength=64;nameOpt.accessibleName="Selected region name";
            s.input("canvas.name."+key,{x,top+44,half,28},r->name,[&g,id](std::string v){if(auto* q=g.find(id))q->name=std::move(v);},nameOpt);
            s.button("canvas.topology."+key,{x+half+6,top+44,half,28},topologyNames[static_cast<unsigned>(r->topology)],[&g,id]{if(auto* q=g.find(id))q->topology=static_cast<Topology>((static_cast<unsigned>(q->topology)+1)%static_cast<unsigned>(Topology::Count));});
            s.text({x,top+76,half,18},RegionGraph::number(r->neuronText)==r->neurons?"Neurons":"Neurons !",p.typography(11));
            s.text({x+half+6,top+76,half,18},RegionGraph::number(r->internalText)==r->internal?"Internal synapses":"Internal synapses !",p.typography(11));
            exoui::InputOptions numOpt;numOpt.maxLength=15;numOpt.accessibleName="Selected neuron count";
            s.input("canvas.neurons."+key,{x,top+94,half,26},r->neuronText,[&g,id](std::string v){g.neurons(id,v);},numOpt);
            numOpt.accessibleName="Selected internal synapse count";
            s.input("canvas.internal."+key,{x+half+6,top+94,half,26},r->internalText,[&g,id](std::string v){g.internal(id,v);},numOpt);
        }
        const float cy=top+128;
        viewport={x,cy,w,std::max(0.f,rect.bottom()-cy-8)};
        targets.clear();
        s.rect(viewport,p.chrome);
        s.pushClip(viewport);
        // Keep all target geometry for trace anchors; cull drawing of offscreen cards.
        for(auto& r:g.regions)if(selected!=r.id)targets.push_back(geometry(g,r));
        if(auto* r=selected?g.find(*selected):nullptr)targets.push_back(geometry(g,*r));
        auto target=[&](std::uint32_t id)->const Target*{for(auto& q:targets)if(q.id==id)return &q;return nullptr;};
        if(trace){
            auto* a=target(trace->first);auto* b=target(trace->second);
            if(a&&b){
                exoui::Point start{a->card.right(),a->out.y+a->out.h/2},end{b->card.x,b->in.y+b->in.h/2};
                s.line(start,end,p.accent,2);
                // Direction marker outside input edge, even when cards overlap.
                float dx=end.x-start.x,dy=end.y-start.y,len=std::hypot(dx,dy);
                if(len>1){dx/=len;dy/=len;
                    s.line(end,{end.x-9*dx+4*dy,end.y-9*dy-4*dx},p.accent,2);
                    s.line(end,{end.x-9*dx-4*dy,end.y-9*dy+4*dx},p.accent,2);
                }
            }
        }
        for(auto& t:targets){
            if(exoui::intersect(t.card,viewport).empty())continue;
            const auto* r=g.find(t.id);auto z=scale(g.view);
            s.rect(t.card,p.surface,4*z);
            s.outline(t.card,selected==t.id?p.accent:p.border,selected==t.id?2.f:1.f,4*z);
            if(g.view.zoom<45)continue;
            auto label=[&](float px,float py,float ww,float hh,std::string text,float size,unsigned weight=400){
                s.text({t.card.x+px*z,t.card.y+py*z,ww*z,hh*z},text,p.typography(std::max(8.f,size*z),weight));
            };
            label(8,7,204,22,r->name,15,600);
            label(8,32,204,18,std::to_string(r->neurons)+" neurons",12);
            label(8,51,204,18,std::to_string(r->internal)+" synapses",12);
            s.rect(t.in,p.active,3*z);s.rect(t.out,g.armed==t.id?p.accent:p.active,3*z);
            label(14,79,82,22,"Input",12);label(129,79,82,22,"Output",12);
        }
        if(drag==Drag::Wire)if(auto* a=target(dragId))
            s.line({a->card.right(),a->out.y+a->out.h/2},pointer,p.accent,2);
        s.popClip();s.outline(viewport,p.border);s.popClip();
    }
};
}
