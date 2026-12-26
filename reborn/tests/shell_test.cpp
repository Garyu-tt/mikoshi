// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/shell.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
void check(bool condition,const char* failure){if(!condition)throw std::runtime_error(failure);}
std::vector<std::string> roots(const exoui::Surface& s){
    std::vector<std::string> ids;
    for(const auto& node:s.accessibility())if(node.role==exoui::AccessibleRole::NavigationItem)ids.push_back(node.id);
    return ids;
}
int main(){
    try {
        reborn::Shell shell;
        const std::vector<std::string> expected{"home","world","factory","life","system"};
        for(const auto dpi:{96.f,120.f,144.f,192.f})for(const auto width:{160.f,400.f,850.f,1363.f,1920.f}){
            shell.compose(width,936.f,dpi);
            check(roots(shell.surface)==expected,"exact route contract");
            check(!shell.surface.render().ops.empty(),"non-empty scene");
        }
        shell.compose(1363,936);
        check(shell.surface.setFocus("home"),"home focus");
        shell.surface.key(exoui::Key::Down);
        check(shell.active==0,"focus must not navigate");
        shell.surface.key(exoui::Key::Enter);
        check(shell.active==1,"explicit activation");
        for(std::size_t i=0;i<expected.size();++i){
            shell.compose(1363,936);
            check(shell.surface.setFocus(expected[i]),"route focus");
            shell.surface.key(exoui::Key::Enter);
            check(shell.active==i,"route activation");
        }
        shell.compose(1363,936);
        check(shell.surface.setFocus("module-3"),"system module focus");
        shell.surface.key(exoui::Key::Enter);
        check(shell.module==3,"module activation");
        shell.compose(1363,936);
        check(shell.surface.setFocus("home"),"home focus again");
        shell.surface.key(exoui::Key::Enter);
        check(shell.active==0&&shell.module==0,"route resets module safely");
        shell.compose(640,720);
        check(shell.surface.setFocus("context-toggle"),"narrow context toggle");
        shell.surface.key(exoui::Key::Enter);
        check(shell.contextOpen,"context opened");
        shell.compose(640,720);
        check(roots(shell.surface)==expected,"overlay must retain five roots");
        check(shell.surface.setFocus("module-1"),"overlay module focus");
        shell.surface.key(exoui::Key::Enter);
        check(shell.module==1&&!shell.contextOpen,"overlay selection closes pane");
        auto& g=shell.nervous.regions;
        auto a=g.add().value(),b=g.add().value();
        check(g.neurons(a,"200000")&&g.neurons(b,"250000")&&g.neurons(1,"50000"),"region counts");
        check(g.total()==500000,"aggregate neuron count");
        check(g.internal(a,"10000000"),"internal graph");
        check(g.connect(a,b)&&!g.connect(a,b)&&!g.connect(a,a),"directed distinct edges");
        check(g.count(a,b,"2000000"),"projection count");
        check(!g.neurons(b,"1"),"prevent invalid projection");
        check(g.cycleKind(a,b)&&!g.cycleKind(a,b),"projection type capacity");
        check(g.count(a,b,"200000")&&g.cycleKind(a,b),"one-to-one valid");
        check(g.erase(b)&&g.projections.empty(),"remove region and incident edge");
        check(!g.erase(1),"retain spinal interface");
        auto& io=shell.nervous.graph;
        check(io.ports[0].size()==52&&io.ports[1].size()==9&&io.ports[2].size()==24,"virtual control count");
        check(io.toggle(reborn::Bus::Motor,"key.W")&&io.connected(reborn::Bus::Motor,"key.W"),"motor port");
        check(io.toggle(reborn::Bus::Sensory,"key.W")&&io.connected(reborn::Bus::Sensory,"key.W"),"sensory port");
        check(!io.toggle(reborn::Bus::Motor,"key.invalid"),"reject nonexistent port");
        shell.active=3;shell.module=1;
        shell.compose(1363,936);
        check(roots(shell.surface)==expected,"nervous editor retains roots");
        check(shell.nervous.targets.size()==85,"all virtual controls rendered");
        check(shell.nervous.regionTargets.size()==2,"region cards rendered");
        auto& targets=shell.nervous.regionTargets;
        auto from=targets[0].out,to=targets[1].in;
        check(shell.nervous.beginDrag(from.x+1,from.y+1),"region drag start");
        check(shell.nervous.endDrag(to.x+1,to.y+1),"region drag end");
        check(g.edge(1,a)!=nullptr,"drag connects regions");
        auto& limits=g;
        while(limits.regions.size()<512)check(limits.add().has_value(),"add region up to limit");
        check(!limits.add(),"region count bound");
        std::cout<<"PASS: 20 size/DPI layouts, five routes, activation, module switching, responsive context, region blueprint and virtual devices\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
