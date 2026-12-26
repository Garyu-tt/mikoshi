// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/shell.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
#include <chrono>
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
        // Use ExoUI's actual pointer dispatch, not direct model callbacks.
        auto click=[&](std::string id){
            auto nodes=shell.surface.accessibility();
            auto it=std::find_if(nodes.begin(),nodes.end(),[&](auto& n){return n.id==id;});
            check(it!=nodes.end()&&it->enabled,"click target");
            auto r=it->bounds;auto x=r.x+r.w/2,y=r.y+r.h/2;
            shell.surface.pointer(exoui::PointerEvent::Down,x,y);
            shell.surface.pointer(exoui::PointerEvent::Up,x,y);
            shell.compose(1363,936);
        };
        shell.compose(1363,936);
        click("region.add");
        check(g.regions.size()==3,"pointer add region");
        click("region.out.2");
        check(g.armed==a,"pointer arm");
        shell.surface.setScrollOffset("nervous.graph",220);
        shell.compose(1363,936);
        click("region.in.4");
        check(g.edge(a,4)!=nullptr,"click connects across scroll");
        shell.surface.setScrollOffset("nervous.graph",0);shell.compose(1363,936);
        auto socket=shell.nervous.sockets[0];
        check(shell.nervous.beginDrag(socket.x+1,socket.y+1),"spinal drag start");
        auto port=std::find_if(shell.nervous.targets.begin(),shell.nervous.targets.end(),[](auto& t){return t.port=="key.A";});
        check(port!=shell.nervous.targets.end(),"key found");
        auto target=port->rect;
        shell.surface.setScrollOffset("nervous.graph",target.y-shell.nervous.viewport.y-40);
        shell.compose(1363,936);
        check(shell.nervous.endDrag(target.x+1,target.y-shell.nervous.offset+1),"scroll drag ends");
        check(io.connected(reborn::Bus::Motor,"key.A"),"scroll drag maps actual key");
        // Loading a smaller graph while scrolled must clamp hit-testing offset
        // to the same value as the rendered content.
        reborn::RegionGraph empty;reborn::NervousGraph emptyIO;
        shell.surface.setScrollOffset("nervous.graph",100000);
        shell.nervous.replaceBlueprint(reborn::blueprint::encode(empty,emptyIO));
        shell.compose(1363,936);
        check(shell.nervous.offset==shell.surface.scrollOffset("nervous.graph"),"offset clamped after load");
        check(g.regions.size()==1&&io.links.empty(),"loaded graph reset");
        shell.compose(640,720);
        check(shell.nervous.targets.size()==85,"narrow key wrapping keeps all endpoints");
        shell.compose(1363,936);
        check(g.neurons(1,"5")&&g.internal(1,"7"),"small generator fixture");
        shell.module=3;shell.compose(1363,936);
        check(!shell.generator.generated&&roots(shell.surface)==expected,"generator must not compile on navigation");
        click("connectome.estimate");
        check(shell.generator.estimate&&shell.generator.estimate->edges==7&&!shell.generator.generated,"estimate only via UI");
        auto finish=[&]{for(int i=0;shell.generator.busy()&&i<200;++i){std::this_thread::sleep_for(std::chrono::milliseconds(5));shell.compose(1363,936);}check(!shell.generator.busy(),"background job timeout");};
        click("connectome.generate");finish();
        check(shell.generator.generated&&shell.generator.generated->graph.size.edges==7,"explicit generator UI");
        click("connectome.clear");
        check(!shell.generator.generated&&!shell.generator.estimate,"clear generator UI");
        shell.generator.seedText="invalid";click("connectome.generate");
        check(!shell.generator.generated&&!shell.generator.status.empty(),"invalid seed rejected");
        shell.generator.seedText="42";click("connectome.generate");finish();
        check(bool(shell.generator.generated),"retry");
        shell.module=1;shell.compose(1363,936);
        check(!shell.generator.generated,"leaving generator releases output");
        shell.module=3;shell.compose(1363,936);click("connectome.generate");
        shell.module=1;shell.compose(1363,936);finish();
        check(!shell.generator.generated,"leaving during generation discards output");
        shell.module=3;shell.compose(1363,936);click("connectome.generate");finish();
        auto address=shell.generator.generated->graph.edges.get();
        click("connectome.adopt");check(shell.runtime.active&&!shell.generator.generated&&shell.runtime.active->graph.edges.get()==address,"runtime owns same allocation");
        shell.module=1;shell.compose(1363,936);check(shell.runtime.active&&g.neurons(1,"10"),"runtime survives navigation and blueprint edits");
        shell.module=3;shell.compose(1363,936);
        check(shell.runtime.active->graph.size.neurons==5,"runtime snapshot independent of edited blueprint");
        auto nodes=shell.surface.accessibility();
        auto genButton=std::find_if(nodes.begin(),nodes.end(),[](auto& n){return n.id=="connectome.generate";});
        check(genButton!=nodes.end()&&!genButton->enabled,"generation disabled while runtime owns graph");
        std::atomic_bool exported=false;
        shell.generator.onExport=[&](reborn::archive::Snapshot p){shell.generator.exportFile(std::move(p),[&](const auto& artifact,const auto& cancel){
            std::ostringstream out(std::ios::binary);reborn::archive::encode(out,artifact,&cancel);
            exported=!out.str().empty();
        });};
        shell.compose(1363,936);click("connectome.export");
        shell.module=1;shell.compose(1363,936);finish();
        check(exported&&shell.runtime.active,"export completes across navigation");
        shell.module=3;shell.compose(1363,936);click("connectome.release");check(!shell.runtime.active,"explicit release");
        
        // Common scheduler belongs to the shell, never the current tab/paint.
        shell.active=1;shell.module=2;shell.compose(1363,936);
        check(shell.scheduler.liveTicks()==0&&roots(shell.surface)==expected,"scheduler paused by default");
        shell.compose(640,720);check(roots(shell.surface)==expected,"scheduler narrow navigation");
        shell.compose(1363,936);
        click("simulation.step");check(shell.scheduler.liveTicks()==1,"scheduler step UI");
        click("simulation.run");check(shell.scheduler.running(),"scheduler run UI");
        for(int i=0;i<10;++i)shell.compose(1363,936);
        check(shell.scheduler.liveTicks()==1,"repaint cannot tick scheduler");
        shell.active=4;shell.module=0;shell.compose(1363,936);
        shell.scheduler.pump();check(shell.scheduler.liveTicks()==2,"clock persists across modules");
        shell.active=1;shell.module=2;shell.compose(1363,936);
        click("simulation.pause");check(!shell.scheduler.running(),"scheduler pause UI");
        click("simulation.replay");check(shell.scheduler.replaying(),"scheduler replay UI");
        click("simulation.step");click("simulation.step");
        check(shell.scheduler.replayTicks()==2&&shell.scheduler.replayDigest()==shell.scheduler.liveDigest(),"replay UI exact trace");
        click("simulation.replay");click("simulation.reset");
        check(shell.scheduler.liveTicks()==0&&!shell.scheduler.replaying(),"scheduler reset UI");
        shell.active=0;shell.module=0;shell.compose(1363,936);
        for(const auto& n:shell.surface.accessibility())check(n.id.find("simulation.")!=0,"Home remains read-only");

        // Native bridge module is opt-in; UI detach must pause the clock.
        shell.active=1;shell.module=0;shell.compose(1363,936);
        check(!shell.mailbox.active()&&shell.scheduler.bridgeState()==reborn::world::Bridge::State::Detached,"no default mailbox");
        auto parent=std::filesystem::temp_directory_path()/("mk-shell-mailbox-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        check(std::filesystem::create_directory(parent),"mailbox UI fixture");
        struct MailboxCleanup{std::filesystem::path path;~MailboxCleanup(){std::error_code ec;std::filesystem::remove_all(path,ec);}} mailboxCleanup{parent};
        check(shell.mailbox.start(shell.scheduler,parent,123),"explicit mailbox UI fixture");
        shell.compose(1363,936);click("world.bridge.detach");
        check(!shell.mailbox.active()&&!shell.scheduler.wantsPulse(),"UI detach no fallback");

        auto& limits=g;
        while(limits.regions.size()<512)check(limits.add().has_value(),"add region up to limit");
        check(!limits.add(),"region count bound");
        std::cout<<"PASS: 20 size/DPI layouts, five routes, activation, module switching, responsive context, region blueprint, virtual devices, pointer and cross-scroll drag, explicit generator and scheduler UI\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
