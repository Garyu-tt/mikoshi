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
        auto canonical=blueprint::encode(g,io);
        RegionGraph restored;NervousGraph restoredIO;
        blueprint::decode(canonical,restored,restoredIO);
        check(blueprint::encode(restored,restoredIO)==canonical,"round trip");
        check(restored.nextId==g.nextId&&restored.regions[0].id==a,"stable ids and layout order");
        unsigned rejects=0;
        auto reject=[&](std::string invalid){
            bool failed=false;try{blueprint::decode(invalid,restored,restoredIO);}catch(const std::exception&){failed=true;}
            check(failed,"invalid input accepted");
            check(blueprint::encode(restored,restoredIO)==canonical,"load must be transactional");++rejects;
        };
        auto change=[&](std::string from,std::string to){auto s=canonical;auto p=s.find(from);check(p!=std::string::npos,"fixture");s.replace(p,from.size(),to);reject(s);};
        change("MIKOSHI_BLUEPRINT 1","MIKOSHI_BLUEPRINT 2");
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
        std::cout<<"PASS: versioned roundtrip, "<<rejects<<" malformed inputs, invalid UI edit\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
