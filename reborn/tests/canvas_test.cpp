// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/shell.hpp"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace reborn;
void check(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
int main(){
    try{
        Shell sh;sh.active=3;sh.module=1;
        auto& e=sh.nervous;auto& g=e.regions;auto& c=e.canvas;
        auto a=g.add().value(),b=g.add().value();
        g.find(a)->position={250,0};g.find(b)->position={0,180};
        auto compose=[&]{sh.compose(1363,936);};
        auto click=[&](const std::string& id){
            auto nodes=sh.surface.accessibility();
            auto i=std::find_if(nodes.begin(),nodes.end(),[&](auto& n){return n.id==id;});
            check(i!=nodes.end()&&i->enabled&&!i->bounds.empty(),"toolbar hit missing");
            auto r=i->bounds;sh.surface.pointer(exoui::PointerEvent::Down,r.x+r.w/2,r.y+r.h/2);
            sh.surface.pointer(exoui::PointerEvent::Up,r.x+r.w/2,r.y+r.h/2);compose();
        };
        auto target=[&](std::uint32_t id){for(auto& t:c.targets)if(t.id==id)return t;throw std::runtime_error("missing target");};
        compose();click("canvas.toggle");check(e.canvasMode,"canvas mode reachable");
        click("canvas.fit");check(c.targets.size()==3,"target geometry");
        auto start=g.find(a)->position;auto t=target(a).card;auto x=t.x+t.w/2,y=t.y+t.h/4;
        check(e.beginDrag(x,y),"card down");check(e.moveDrag(x+58,y+30),"card move");compose();
        check(e.endDrag(x+58,y+30),"card up");compose();
        auto moved=g.find(a)->position;check(moved.x>start.x&&moved.y>start.y&&c.selected==a,"world move and select");
        // Cancel is a rollback, not a second move.
        t=target(a).card;x=t.x+t.w/2;y=t.y+t.h/4;
        check(e.beginDrag(x,y)&&e.moveDrag(x-40,y-10),"cancel fixture");e.cancelDrag();compose();
        check(g.find(a)->position==moved&&!e.activeDrag(),"cancel restores position");
        // Background drag pans without changing any node position.
        auto panBefore=g.view;auto blank=exoui::Point{c.viewport.x+5,c.viewport.y+5};
        check(!c.hit(blank.x,blank.y),"blank pan fixture");
        check(e.beginDrag(blank.x,blank.y)&&c.drag==RegionCanvas::Drag::Pan,"pan down");
        check(e.moveDrag(blank.x+25,blank.y+15)&&e.endDrag(blank.x+25,blank.y+15),"pan up");compose();
        check(g.view.x<panBefore.x&&g.view.y<panBefore.y&&g.find(a)->position==moved,"pan camera only");
        check(e.beginDrag(blank.x,blank.y),"cancel pan fixture");e.moveDrag(blank.x+20,blank.y+20);
        auto panned=g.view;e.cancelDrag();compose();check(g.view!=panned,"pan cancel rollback");
        // Camera anchor remains fixed within one screen DIP after zoom rounding.
        exoui::Point anchor{c.viewport.x+c.viewport.w*.25f,c.viewport.y+c.viewport.h*.25f};
        auto world=CanvasPosition{static_cast<int>(std::round(g.view.x+(anchor.x-c.center().x)/c.scale(g.view))),
                                  static_cast<int>(std::round(g.view.y+(anchor.y-c.center().y)/c.scale(g.view)))};
        auto before=c.screen(g.view,world);int old=g.view.zoom;
        // Fit may start at 100%; zoom-in must still be supported.
        check(e.wheel(anchor.x,anchor.y,60)&&g.view.zoom==old,"fractional wheel");
        check(e.wheel(anchor.x,anchor.y,60)&&g.view.zoom>old,"cursor zoom");
        auto after=c.screen(g.view,world);check(std::abs(before.x-after.x)<2&&std::abs(before.y-after.y)<2,"zoom anchor");
        check(!e.wheel(c.viewport.x-1,c.viewport.y,120),"outside viewport wheel");
        for(int i=0;i<10;++i)e.wheel(anchor.x,anchor.y,2400);
        check(g.view.zoom==CanvasView::maxZoom,"max zoom gate");
        for(int i=0;i<10;++i)e.wheel(anchor.x,anchor.y,-2400);
        check(g.view.zoom==CanvasView::minZoom,"min zoom gate");
        click("canvas.fit");
        // Two distinct cards at a usable zoom; output->input uses canvas coords.
        g.find(a)->position={250,0};g.view={235,56,100};compose();
        auto from=target(1).out,to=target(a).in;
        check(e.beginDrag(from.x+3,from.y+3),"wire down");compose();
        check(e.moveDrag(to.x+3,to.y+3)&&e.endDrag(to.x+3,to.y+3),"wire up");compose();
        check(g.edge(1,a)&&e.traced==CanvasEdge{1,a},"directed wire");
        check(g.connect(a,b),"another projection");click("canvas.trace");
        check(e.traced==CanvasEdge{a,b},"trace cycles incident");
        click("canvas.next");check(c.selected==b,"dense navigation");
        // Select via inspector and ordinary ExoUI keyboard dispatch.
        check(sh.surface.setFocus("canvas.neurons."+std::to_string(b)),"inspector input");
        sh.surface.key(exoui::Key::A,{false,true});
        sh.surface.text("19");compose();check(g.find(b)->neurons==19,"inspector edits model");
        // A saved moved position and camera are independent of card reordering.
        auto saved=g.find(a)->position;auto view=g.view;check(g.reorder(a,-1),"reorder");
        auto data=blueprint::encode(g,e.graph);e.replaceBlueprint(data);compose();
        check(g.find(a)->position==saved&&g.view==view,"persisted layout");
        // Topmost selection wins overlap; hidden controls can't join.
        g.find(a)->position=g.find(b)->position={0,0};g.view={110,56,100};c.selected=b;compose();
        auto top=target(b).card;check(c.hit(top.x+10,top.y+10)->id==b,"overlap topmost");
        c.selected.reset();g.view.zoom=10;compose();
        auto small=target(b).out;auto hit=c.hit(small.x+1,small.y+1);
        check(hit&&e.beginDrag(small.x+1,small.y+1)&&c.drag==RegionCanvas::Drag::Move,"ports hidden at low zoom");
        e.cancelDrag();compose();
        // Build maximum-size blueprint only: no neuron or synapse arrays.
        while(g.regions.size()<512){
            auto id=g.add().value();auto pos=g.find(id)->position;
            for(auto& r:g.regions)if(r.id!=id)
                check(pos.x>=r.position.x+CanvasView::cardWidth||r.position.x>=pos.x+CanvasView::cardWidth||
                      pos.y>=r.position.y+CanvasView::cardHeight||r.position.y>=pos.y+CanvasView::cardHeight,"new card must not overlap");
        }
        click("canvas.fit");check(c.targets.size()==512&&g.view.zoom>=CanvasView::minZoom,"dense fit");
        auto regionBefore=c.selected;click("canvas.next");check(c.selected!=regionBefore&&g.view.zoom>=70,"center selected dense card");
        const auto ops=sh.surface.render().ops.size();check(ops<1200,"offscreen cards culled");
        sh.compose(640,720);check(c.viewport.h>0,"narrow canvas");
        sh.compose(1363,936,144);check(c.targets.size()==512,"DPI geometry");
        compose();click("canvas.toggle");check(!e.canvasMode&&e.regionTargets.size()==512,"detail list retained");
        std::cout<<"PASS: canvas move/cancel, pan, anchored bounded zoom, directed wiring, trace, inspector, layout roundtrip, overlap, 512-card fit/culling, responsive list\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
