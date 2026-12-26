// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/connectome.hpp"
#include <iostream>
#include <set>
using namespace reborn;
namespace c=reborn::connectome;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
std::set<std::pair<std::uint64_t,std::uint64_t>> verify(const c::Graph& graph){
    std::set<std::pair<std::uint64_t,std::uint64_t>> keys;
    for(std::uint64_t k=0;k<graph.size.edges;++k){
        const auto& e=graph.edges[k];check(e.from<graph.size.neurons&&e.to<graph.size.neurons&&e.from!=e.to,"invalid endpoint");
        check(keys.emplace(e.from,e.to).second,"duplicate edge");
    }
    return keys;
}
int main(){
    try{
        NervousGraph io;unsigned combinations=0;
        for(unsigned type=0;type<unsigned(Topology::Count);++type){
            for(unsigned n=0;n<=12;++n)for(unsigned count=0;count<=n*(n?n-1:0);++count){
                RegionGraph g;check(g.neurons(1,std::to_string(n))&&g.internal(1,std::to_string(count)),"fixture");
                g.find(1)->topology=static_cast<Topology>(type);
                auto e=c::estimate(g,io);auto graph=c::generate(g,io,123,e.bytes);
                check(graph.size.edges==count&&verify(graph).size()==count,"wrong cardinality");
                ++combinations;
            }
        }
        for(unsigned type=0;type<unsigned(ProjectionKind::Count);++type)for(unsigned a=0;a<=7;++a)for(unsigned b=0;b<=7;++b){
            auto kind=static_cast<ProjectionKind>(type);auto cap=RegionGraph::capacity(a,b,kind);
            for(unsigned count=0;count<=cap;++count){
                RegionGraph g;auto id=g.add().value();check(g.neurons(1,std::to_string(a))&&g.neurons(id,std::to_string(b))&&g.connect(1,id),"fixture");
                g.edge(1,id)->kind=kind;check(g.count(1,id,std::to_string(count)),"projection fixture");
                auto graph=c::generate(g,io,38,c::estimate(g,io).bytes);verify(graph);
                std::set<std::uint64_t> sources,targets;
                for(unsigned i=0;i<count;++i){
                    auto e=graph.edges[i];check(e.from<a&&e.to>=a,"projection direction");
                    if(kind==ProjectionKind::OneToOne)check(sources.insert(e.from).second&&targets.insert(e.to).second,"one-to-one uniqueness");
                    if(kind==ProjectionKind::Topographic&&i<a)check(e.to-a==e.from*b/a,"initial topographic mapping");
                }
                ++combinations;
            }
        }
        RegionGraph g;auto a=g.add().value();check(g.neurons(1,"17")&&g.neurons(a,"21")&&g.internal(1,"41")&&g.connect(1,a)&&g.count(1,a,"53"),"fixture");
        auto estimate=c::estimate(g,io);auto one=c::generate(g,io,42,estimate.bytes);
        check(g.reorder(a,-1),"reorder");g.find(a)->position={-1000,99};g.view={-500,400,33};auto two=c::generate(g,io,42,estimate.bytes);
        auto other=c::generate(g,io,43,estimate.bytes);bool different=false;
        for(std::uint64_t i=0;i<estimate.edges;++i){check(one.edges[i]==two.edges[i],"stable ID and layout independence");different|=!(one.edges[i]==other.edges[i]);}
        check(different,"different seed");
        bool denied=false;try{c::generate(g,io,42,estimate.bytes-1);}catch(const std::exception&){denied=true;}check(denied,"budget gate");
        RegionGraph large;check(large.neurons(1,"500000")&&large.internal(1,"100000000"),"large estimate fixture");
        auto big=c::estimate(large,io);check(big.neurons==500000&&big.edges==100000000&&big.bytes>=1600000000ULL,"large arithmetic");
        denied=false;try{c::generate(large,io,42,1024*1024);}catch(const std::exception&){denied=true;}check(denied,"reject large before allocation");
        std::cout<<"PASS: "<<combinations<<" topology/projection cases, deterministic seed, order stability, budget gate; 500k estimate only\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
