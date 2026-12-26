// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "connectome.hpp"
#include <istream>
#include <ostream>
#include <string_view>

namespace reborn::archive {
// A generated structural snapshot, never a running brain. Own the exact
// blueprint used by the generator, not mutable editor state.
struct Artifact {
    connectome::Graph graph;
    std::string blueprintText;
};
using Snapshot=std::shared_ptr<const Artifact>;
inline constexpr std::uint64_t maxGraphBytes=128ULL*1024*1024;
inline Snapshot compile(const RegionGraph& g,const NervousGraph& io,std::uint64_t seed,std::uint64_t budget,const std::atomic_bool* cancel=nullptr){
    auto provenance=blueprint::encode(g,io);
    return std::make_shared<const Artifact>(Artifact{connectome::generate(g,io,seed,std::min(budget,maxGraphBytes),cancel),std::move(provenance)});
}
struct RuntimeSlot {
    Snapshot active;
    bool adopt(Snapshot& candidate){
        if(active||!candidate)return false;
        active=std::move(candidate);return true;
    }
    void release(){active.reset();}
};

inline constexpr std::string_view magic="MKCNCTM1";
inline constexpr std::uint32_t version=1;
inline constexpr std::uint64_t checksumStart=14695981039346656037ULL;
inline void checkCancel(const std::atomic_bool* cancel){
    if(cancel&&cancel->load(std::memory_order_relaxed))throw std::runtime_error("Archive operation cancelled");
}
inline void hashBytes(std::uint64_t& h,const char* data,std::size_t count){
    for(std::size_t i=0;i<count;++i){h^=static_cast<unsigned char>(data[i]);h*=1099511628211ULL;}
}
// Fixed little-endian primitives; no raw C++ structs, padding or native ABI.
// FNV-1a is a corruption check, not cryptographic authentication.
struct Writer {
    std::ostream& out;
    std::uint64_t hash{checksumStart};
    void bytes(std::string_view s,bool hashed=true){
        out.write(s.data(),static_cast<std::streamsize>(s.size()));
        blueprint::require(bool(out),"Archive write failed");
        if(hashed)hashBytes(hash,s.data(),s.size());
    }
    void integer(std::uint64_t n,unsigned width=8,bool hashed=true){
        char b[8];for(unsigned i=0;i<width;++i)b[i]=static_cast<char>((n>>(8*i))&255);
        bytes({b,width},hashed);
    }
};
struct Reader {
    std::istream& in;
    std::uint64_t hash{checksumStart};
    void bytes(char* p,std::size_t n,bool hashed=true){
        in.read(p,static_cast<std::streamsize>(n));
        blueprint::require(in.gcount()==static_cast<std::streamsize>(n)&&!in.bad(),"Truncated or unreadable archive");
        if(hashed)hashBytes(hash,p,n);
    }
    std::uint64_t integer(unsigned width=8,bool hashed=true){
        char b[8];bytes(b,width,hashed);std::uint64_t v{};
        for(unsigned i=0;i<width;++i)v|=std::uint64_t(static_cast<unsigned char>(b[i]))<<(8*i);
        return v;
    }
};
inline void encode(std::ostream& stream,const Artifact& a,const std::atomic_bool* cancel=nullptr){
    checkCancel(cancel);
    const auto& g=a.graph;const auto& e=g.size;
    blueprint::require(!a.blueprintText.empty()&&a.blueprintText.size()<=blueprint::maxBytes,"Invalid archive blueprint");
    RegionGraph regions;NervousGraph io;
    blueprint::decode(a.blueprintText,regions,io);
    blueprint::require(blueprint::encode(regions,io)==a.blueprintText,"Noncanonical archive blueprint");
    auto expected=connectome::estimate(regions,io);
    blueprint::require(expected.regions==e.regions&&expected.neurons==e.neurons&&expected.edges==e.edges&&expected.bytes==e.bytes&&e.bytes<=maxGraphBytes,"Archive graph/blueprint mismatch");
    blueprint::require(g.ranges&&(e.edges==0||g.edges),"Missing archive arrays");
    Writer w{stream};
    w.bytes(magic);w.integer(version,4);w.integer(connectome::algorithmVersion,4);
    w.integer(g.seed);w.integer(a.blueprintText.size(),4);w.integer(e.regions,4);w.integer(e.neurons);w.integer(e.edges);
    w.bytes(a.blueprintText);
    for(std::size_t i=0;i<e.regions;++i){const auto& r=g.ranges[i];w.integer(r.region,4);w.integer(r.first);w.integer(r.count);}
    for(std::uint64_t i=0;i<e.edges;++i){
        if(!(i&4095))checkCancel(cancel);
        const auto& edge=g.edges[i];blueprint::require(edge.from<e.neurons&&edge.to<e.neurons&&edge.from!=edge.to,"Invalid archive edge");
        w.integer(edge.from);w.integer(edge.to);
    }
    checkCancel(cancel);w.integer(w.hash,8,false);
}
// On import, regenerate the expected v1 topology from the embedded
// blueprint and compare every record, avoiding a second edge array or an
// unbounded duplicate-detection table. No state is returned until verified.
inline Snapshot decode(std::istream& stream,std::uint64_t budget,const std::atomic_bool* cancel=nullptr){
    checkCancel(cancel);Reader r{stream};
    char signature[8];r.bytes(signature,8);
    blueprint::require(std::string_view(signature,8)==magic,"Invalid connectome signature");
    blueprint::require(r.integer(4)==version,"Unsupported connectome archive version");
    blueprint::require(r.integer(4)==connectome::algorithmVersion,"Unsupported generator algorithm");
    auto seed=r.integer(),length=r.integer(4),count=r.integer(4),neurons=r.integer(),edges=r.integer();
    blueprint::require(length>0&&length<=blueprint::maxBytes&&count>0&&count<=512,"Invalid archive header");
    std::string provenance(static_cast<std::size_t>(length),'\0');r.bytes(provenance.data(),provenance.size());
    RegionGraph regions;NervousGraph io;blueprint::decode(provenance,regions,io);
    blueprint::require(blueprint::encode(regions,io)==provenance,"Noncanonical archive blueprint");
    auto estimate=connectome::estimate(regions,io);
    blueprint::require(estimate.regions==count&&estimate.neurons==neurons&&estimate.edges==edges,"Archive count mismatch");
    blueprint::require(estimate.bytes<=std::min(budget,maxGraphBytes),"Archive exceeds memory budget");
    auto graph=connectome::generate(regions,io,seed,std::min(budget,maxGraphBytes),cancel);
    for(std::size_t i=0;i<count;++i){
        auto id=r.integer(4),first=r.integer(),n=r.integer();const auto& q=graph.ranges[i];
        blueprint::require(id==q.region&&first==q.first&&n==q.count,"Archive range mismatch");
    }
    for(std::uint64_t i=0;i<edges;++i){
        if(!(i&4095))checkCancel(cancel);
        auto from=r.integer(),to=r.integer();const auto& e=graph.edges[i];
        blueprint::require(from==e.from&&to==e.to,"Archive edge mismatch");
    }
    auto expectedHash=r.hash;blueprint::require(r.integer(8,false)==expectedHash,"Archive checksum mismatch");
    blueprint::require(stream.peek()==std::char_traits<char>::eof()&&!stream.bad(),"Trailing archive data");
    checkCancel(cancel);
    return std::make_shared<const Artifact>(Artifact{std::move(graph),std::move(provenance)});
}
}
