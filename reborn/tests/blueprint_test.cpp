// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/blueprint.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using namespace reborn;
void check(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
int main(){
    try{
        RegionGraph g;NervousGraph io;
        auto a=g.add().value(),b=g.add().value();
        g.find(a)->name="Region with spaces / мозг";
        check(g.neurons(1,"8")&&g.neurons(a,"100")&&g.neurons(b,"30"),"counts");
        check(g.internal(a,"99")&&g.connect(a,b)&&g.count(a,b,"30"),"edges");
        g.find(a)->topology=Topology::SmallWorld;
        check(g.cycleKind(a,b)&&g.cycleKind(a,b),"projection kind");
        check(g.reorder(a,-1)&&io.toggle(Bus::Motor,"key.W")&&io.toggle(Bus::Sensory,"pad.D↑"),"order/ports");
        g.find(a)->position={-32768,32768};g.view={-145,222,72};
        auto canonical=blueprint::encode(g,io);
        RegionGraph restored;NervousGraph restoredIO;
        blueprint::decode(canonical,restored,restoredIO);
        check(blueprint::encode(restored,restoredIO)==canonical,"round trip");
        check(restored.find(a)->position==g.find(a)->position&&restored.view==g.view,"canvas roundtrip");
        const std::string legacy="MIKOSHI_BLUEPRINT 1\nNEXT 3\nREGIONS 2\nR 1 1 0 0 0 7370696e616c\nR 2 0 0 0 0 627261696e\nPROJECTIONS 0\nLINKS 0\nEND\n";
        RegionGraph migrated;NervousGraph migratedIO;blueprint::decode(legacy,migrated,migratedIO);
        check(migrated.regions[0].position==CanvasView::grid(0)&&migrated.regions[1].position==CanvasView::grid(1)&&migrated.view==CanvasView{},"v1 migration");
        check(blueprint::encode(migrated,migratedIO).starts_with("MIKOSHI_BLUEPRINT 2\n"),"v1 saves as v2");
        check(restored.nextId==g.nextId&&restored.regions[0].id==a,"stable ids and layout order");
        unsigned rejects=0;
        auto reject=[&](std::string invalid){
            bool failed=false;try{blueprint::decode(invalid,restored,restoredIO);}catch(const std::exception&){failed=true;}
            check(failed,"invalid input accepted");
            check(blueprint::encode(restored,restoredIO)==canonical,"load must be transactional");++rejects;
        };
        auto change=[&](std::string from,std::string to){auto s=canonical;auto p=s.find(from);check(p!=std::string::npos,"fixture");s.replace(p,from.size(),to);reject(s);};
        change("MIKOSHI_BLUEPRINT 2","MIKOSHI_BLUEPRINT 3");
        change("-32768 32768","-32769 32768");
        change("-32768 32768","0 32769");
        change("VIEW -145 222 72","VIEW -65537 222 72");
        change("VIEW -145 222 72","VIEW -145 222 0");
        change("VIEW -145 222 72","VIEW -145 222 201");
        change("VIEW -145 222 72","VIEW -145 NaN 72");
        change("VIEW -145 222 72","VIEW 999999999999 222 72");
        change("VIEW -145 222 72\n","");
        change("NEXT 4","NEXT 3");
        change("REGIONS 3","REGIONS 513");
        change("R 2 0","R 1 0");
        change("R 1 1","R 1 0");
        change("P 2 3 30 2","P 2 3 31 2");
        change("P 2 3 30 2","P 2 99 30 2");
        change("P 2 3 30 2","P 2 3 30 99");
        change("R 2 0 100 99 1","R 2 0 1 99 1");
        change("L 0 6b65792e57","L 0 66616b65");
        change("LINKS 2","LINKS 171");
        change("END\n","END\nJUNK\n");
        reject(canonical.substr(0,canonical.size()-3));
        reject(std::string(blueprint::maxBytes+1,'x'));
        g.find(a)->neuronText="garbage";
        bool rejected=false;try{blueprint::encode(g,io);}catch(const std::exception&){rejected=true;}
        check(rejected,"invalid UI edit cannot silently save previous value");
        std::cout<<"PASS: v2 canvas roundtrip, v1 migration, "<<rejects<<" malformed inputs, invalid UI edit\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
