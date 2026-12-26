// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "blueprint.hpp"
#include <memory>
#include <atomic>
#include <numeric>

namespace reborn::connectome {
// R001 generates directed, unweighted structural edges only. No neuron states,
// training, virtual-device routing, or physiological interpretation.
inline constexpr unsigned algorithmVersion=1;
struct Edge { std::uint64_t from{},to{}; bool operator==(const Edge&)const=default; };
struct Range { std::uint32_t region{}; std::uint64_t first{},count{}; };
struct Estimate { std::uint64_t neurons{},edges{},bytes{}; std::size_t regions{}; };
struct Graph {
    Estimate size;
    std::uint64_t seed{};
    std::unique_ptr<Range[]> ranges;
    std::unique_ptr<Edge[]> edges;
};
inline constexpr auto u64max=std::numeric_limits<std::uint64_t>::max();
inline std::uint64_t sum(std::uint64_t a,std::uint64_t b){
    blueprint::require(b<=u64max-a,"Connectome size overflow");return a+b;
}
inline std::uint64_t product(std::uint64_t a,std::uint64_t b){
    blueprint::require(!a||b<=u64max/a,"Connectome byte size overflow");return a*b;
}
inline Estimate estimate(const RegionGraph& g,const NervousGraph& io){
    blueprint::validate(g,io);
    Estimate e;e.regions=g.regions.size();
    for(const auto& r:g.regions){e.neurons=sum(e.neurons,r.neurons);e.edges=sum(e.edges,r.internal);}
    for(const auto& p:g.projections)e.edges=sum(e.edges,p.synapses);
    e.bytes=sum(product(e.regions,sizeof(Range)),product(e.edges,sizeof(Edge)));
    return e;
}
// SplitMix64 and coprime stride traversal: each candidate visited exactly once
// using constant scratch space. This is deterministic pseudo-random ordering,
// not independent Bernoulli or uniformly sampled graphs.
inline std::uint64_t mix(std::uint64_t x){
    x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);
}
struct Walk {
    std::uint64_t n{},pos{},step{};
    Walk(std::uint64_t count,std::uint64_t seed):n(count){
        if(n<=1)return;
        pos=mix(seed)%n;step=1+mix(seed^0x6a09e667f3bcc909ULL)%(n-1);
        while(std::gcd(step,n)!=1)if(++step==n)step=1;
    }
    std::uint64_t next(){
        auto v=pos;
        if(n>1)pos=pos>=n-step?pos-(n-step):pos+step;
        return v;
    }
};
inline std::uint64_t nearOffset(std::uint64_t i,std::uint64_t n) {
    // Complete permutation of [1,n): +1,-1,+2,-2,...
    auto distance=i/2+1;return i%2?n-distance:distance;
}
inline std::uint64_t nearTarget(std::uint64_t center,std::uint64_t i,std::uint64_t n){
    return i?(center+nearOffset(i-1,n))%n:center;
}
template<class Emit> void pairs(std::uint64_t a,std::uint64_t b,std::uint64_t count,std::uint64_t seed,Emit emit){
    Walk w(a*b,seed);
    for(std::uint64_t k=0;k<count;++k){auto x=w.next();emit(x/b,x%b);}
}
template<class Emit> void internal(const Region& r,std::uint64_t seed,Emit emit){
    auto n=r.neurons,left=r.internal;if(!left)return;
    auto put=[&](std::uint64_t a,std::uint64_t b){emit(a,b);--left;};
    if(r.topology==Topology::RandomSparse){
        Walk w(n*(n-1),seed);
        while(left){auto x=w.next(),a=x/(n-1),b=x%(n-1);put(a,b+(b>=a));}
    }else if(r.topology==Topology::Layered){
        // Two contiguous layers. Prioritize forward, then feedback, then
        // intra-layer edges so every validated density is representable.
        auto a=n/2,b=n-a;
        auto cross=[&](std::uint64_t x,std::uint64_t y,std::uint64_t startA,std::uint64_t startB,std::uint64_t salt){
            auto count=std::min(left,x*y);
            pairs(x,y,count,seed^salt,[&](auto i,auto j){put(startA+i,startB+j);});
        };
        cross(a,b,0,a,1);cross(b,a,a,0,2);
        auto within=[&](std::uint64_t size,std::uint64_t start,std::uint64_t salt){
            if(size<2)return;
            auto count=std::min(left,size*(size-1));Walk w(size*(size-1),seed^salt);
            for(std::uint64_t k=0;k<count;++k){auto x=w.next(),i=x/(size-1),j=x%(size-1);put(start+i,start+j+(j>=i));}
        };
        within(a,0,3);within(b,a,4);
    }else if(r.topology==Topology::Lattice){
        // Rectangular grid with a possibly incomplete last row.
        std::uint64_t width=1;while(width*width<n)++width;
        auto neighbor=[&](std::uint64_t a,std::uint64_t b){
            auto d=a>b?a-b:b-a;return d==width||(d==1&&a/width==b/width);
        };
        Walk sources(n,seed);
        for(std::uint64_t i=0;i<n&&left;++i){
            auto a=sources.next();
            if(left&&a%width&&a>0)put(a,a-1);
            if(left&&a%width+1<width&&a+1<n)put(a,a+1);
            if(left&&a>=width)put(a,a-width);
            if(left&&a+width<n)put(a,a+width);
        }
        if(left){
            Walk w(n*(n-1),seed^0x1234);
            while(left){auto x=w.next(),a=x/(n-1),b=x%(n-1);b+=b>=a;if(!neighbor(a,b))put(a,b);}
        }
    }else{
        // Ring: nearest cyclic neighbors first. Small-world-inspired:
        // preserve the two nearest offset phases, then choose distinct
        // longer-range offset phases in a seed-dependent order.
        auto local=std::min<std::uint64_t>(2,n-1);
        Walk distant(n-1-local,seed^0x9876);
        for(std::uint64_t phase=0;left;++phase){
            auto index=(r.topology==Topology::SmallWorld&&phase>=local)?local+distant.next():phase;
            auto offset=nearOffset(index,n);Walk sources(n,seed^mix(phase));
            for(std::uint64_t j=0;j<n&&left;++j){auto a=sources.next();put(a,(a+offset)%n);}
        }
    }
}
template<class Emit> void project(const Projection& p,std::uint64_t a,std::uint64_t b,std::uint64_t seed,Emit emit){
    if(!p.synapses)return;
    if(p.kind==ProjectionKind::RandomSparse){pairs(a,b,p.synapses,seed,emit);return;}
    if(p.kind==ProjectionKind::OneToOne){
        auto m=std::min(a,b);Walk w(m,seed);
        for(std::uint64_t i=0;i<p.synapses;++i){auto k=w.next();emit(k*a/m,k*b/m);}
        return;
    }
    // Topographic: normalized source-to-target position, then progressively
    // more distant target positions, with cyclic boundary conditions.
    auto left=p.synapses;
    for(std::uint64_t phase=0;left;++phase){
        Walk w(a,seed^mix(phase));
        for(std::uint64_t i=0;i<a&&left;++i){auto s=w.next();emit(s,nearTarget(s*b/a,phase,b));--left;}
    }
}
inline Graph generate(const RegionGraph& g,const NervousGraph& io,std::uint64_t seed,std::uint64_t maxOutputBytes,const std::atomic_bool* cancelled=nullptr){
    auto e=estimate(g,io);
    auto checkCancel=[&]{if(cancelled&&cancelled->load(std::memory_order_relaxed))throw std::runtime_error("Generation cancelled");};
    checkCancel();
    blueprint::require(e.bytes<=maxOutputBytes&&e.bytes<=std::numeric_limits<std::size_t>::max(),"Connectome output exceeds memory budget");
    Graph out{e,seed,std::make_unique<Range[]>(e.regions),{}};
    if(e.edges)out.edges=std::make_unique<Edge[]>(static_cast<std::size_t>(e.edges));
    std::array<const Region*,512> regions{};
    for(std::size_t i=0;i<e.regions;++i)regions[i]=&g.regions[i];
    std::sort(regions.begin(),regions.begin()+e.regions,[](auto a,auto b){return a->id<b->id;});
    std::uint64_t first=0,k=0;
    auto emit=[&](std::uint64_t a,std::uint64_t b){if((k&4095)==0)checkCancel();out.edges[k++]={a,b};};
    for(std::size_t i=0;i<e.regions;++i){
        auto& r=*regions[i];out.ranges[i]={r.id,first,r.neurons};
        internal(r,mix(seed^r.id),[&](auto a,auto b){emit(first+a,first+b);});
        first+=r.neurons;
    }
    std::array<const Projection*,4096> projections{};
    for(std::size_t i=0;i<g.projections.size();++i)projections[i]=&g.projections[i];
    std::sort(projections.begin(),projections.begin()+g.projections.size(),[](auto a,auto b){return std::pair{a->from,a->to}<std::pair{b->from,b->to};});
    auto range=[&](std::uint32_t id)->const Range&{
        auto it=std::lower_bound(out.ranges.get(),out.ranges.get()+e.regions,id,[](const auto& r,auto i){return r.region<i;});
        return *it;
    };
    for(std::size_t i=0;i<g.projections.size();++i){
        const auto& p=*projections[i];const auto& a=range(p.from);const auto& b=range(p.to);
        project(p,a.count,b.count,mix(seed^(std::uint64_t(p.from)<<32)^p.to),[&](auto s,auto t){emit(a.first+s,b.first+t);});
    }
    checkCancel();
    blueprint::require(k==e.edges,"Connectome generator cardinality mismatch");
    return out;
}
}
