// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "regions.hpp"
#include "device_ports.hpp"
#include <limits>
#include <set>
#include <sstream>
#include <string_view>
#include <stdexcept>

namespace reborn::blueprint {
inline constexpr std::size_t maxBytes=1024*1024;
inline constexpr unsigned version=2;

// Valid UTF-8, excluding C0/C1 controls and malformed encodings. UI limit is
// 64 code points. Names are encoded in hex so no whitespace is ambiguous.
inline bool validName(std::string_view s){
    if(s.empty()||s.size()>256)return false;
    unsigned count=0;
    for(std::size_t i=0;i<s.size();){
        auto c=static_cast<unsigned char>(s[i++]);unsigned cp{},n{},min{};
        if(c<0x80){cp=c;}
        else if(c>=0xc2&&c<=0xdf){cp=c&31;n=1;min=0x80;}
        else if(c>=0xe0&&c<=0xef){cp=c&15;n=2;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){cp=c&7;n=3;min=0x10000;}
        else return false;
        if(i+n>s.size())return false;
        for(unsigned j=0;j<n;++j){auto b=static_cast<unsigned char>(s[i++]);if((b&0xc0)!=0x80)return false;cp=(cp<<6)|(b&63);}
        if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||cp<32||(cp>=127&&cp<=159)||++count>64)return false;
    }
    return true;
}
inline std::string hex(std::string_view s){
    constexpr char digits[]="0123456789abcdef";
    std::string out;out.reserve(s.size()*2);
    for(unsigned char c:s){out+=digits[c>>4];out+=digits[c&15];}return out;
}
inline std::string unhex(std::string_view s){
    if(s.empty()||s.size()>512||s.size()%2)throw std::runtime_error("Invalid text encoding");
    auto digit=[](char c)->unsigned{if(c>='0'&&c<='9')return unsigned(c-'0');if(c>='a'&&c<='f')return unsigned(c-'a'+10);throw std::runtime_error("Invalid hex digit");};
    std::string out;out.reserve(s.size()/2);
    for(std::size_t i=0;i<s.size();i+=2)out+=static_cast<char>(digit(s[i])*16+digit(s[i+1]));
    return out;
}
inline void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline void validate(const RegionGraph& g,const NervousGraph& io){
    require(!g.regions.empty()&&g.regions.size()<=512,"Invalid region count");
    require(g.projections.size()<=4096,"Too many projections");
    require(g.view.valid(),"Invalid canvas view");
    std::set<std::uint32_t> ids;
    unsigned spinal=0;
    for(auto& r:g.regions){
        require(r.id>0&&r.id<g.nextId&&ids.insert(r.id).second,"Invalid or duplicate region ID");
        if(r.spinal){++spinal;require(r.id==1,"Spinal ID must be 1");}
        require(CanvasView::validPosition(r.position),"Invalid canvas position");
        require(validName(r.name),"Region name is empty, invalid UTF-8 or too long");
        require(r.neurons<=RegionGraph::maxRegionNeurons&&r.internal<=RegionGraph::maxInternal(r.neurons),"Invalid internal capacity");
        require(static_cast<unsigned>(r.topology)<static_cast<unsigned>(Topology::Count),"Unknown topology");
        require(RegionGraph::number(r.neuronText)==r.neurons&&RegionGraph::number(r.internalText)==r.internal,"Correct invalid numeric edits before saving");
    }
    require(spinal==1,"Exactly one spinal region is required");
    std::set<std::pair<std::uint32_t,std::uint32_t>> edges;
    for(auto& p:g.projections){
        const auto *a=g.find(p.from),*b=g.find(p.to);
        require(a&&b&&a!=b&&edges.emplace(p.from,p.to).second,"Invalid or duplicate projection");
        require(static_cast<unsigned>(p.kind)<static_cast<unsigned>(ProjectionKind::Count),"Unknown projection type");
        require(p.synapses<=RegionGraph::capacity(a->neurons,b->neurons,p.kind),"Projection exceeds capacity");
        require(RegionGraph::number(p.countText)==p.synapses,"Correct invalid projection count before saving");
    }
    std::set<std::pair<unsigned,std::string>> links;
    require(io.links.size()<=170,"Too many virtual links");
    for(auto& l:io.links){
        auto bus=static_cast<unsigned>(l.bus);
        require(bus<=1&&io.exists(l.port)&&links.emplace(bus,l.port).second,"Invalid or duplicate virtual link");
    }
}
inline std::string encode(const RegionGraph& g,const NervousGraph& io){
    validate(g,io);
    std::ostringstream out;
    out<<"MIKOSHI_BLUEPRINT "<<version<<"\nNEXT "<<g.nextId<<"\nREGIONS "<<g.regions.size()<<'\n';
    for(auto& r:g.regions)out<<"R "<<r.id<<' '<<r.spinal<<' '<<r.neurons<<' '<<r.internal<<' '<<static_cast<unsigned>(r.topology)<<' '<<hex(r.name)<<' '<<r.position.x<<' '<<r.position.y<<'\n';
    out<<"PROJECTIONS "<<g.projections.size()<<'\n';
    for(auto& p:g.projections)out<<"P "<<p.from<<' '<<p.to<<' '<<p.synapses<<' '<<static_cast<unsigned>(p.kind)<<'\n';
    out<<"LINKS "<<io.links.size()<<'\n';
    for(auto& l:io.links)out<<"L "<<static_cast<unsigned>(l.bus)<<' '<<hex(l.port)<<'\n';
    out<<"VIEW "<<g.view.x<<' '<<g.view.y<<' '<<g.view.zoom<<'\n';
    out<<"END\n";
    auto s=out.str();require(s.size()<=maxBytes,"Blueprint byte limit exceeded");return s;
}
inline void decode(std::string_view data,RegionGraph& target,NervousGraph& targetIO){
    require(data.size()<=maxBytes,"Blueprint byte limit exceeded");
    std::istringstream in{std::string(data)};
    auto token=[&](){std::string t;require(bool(in>>t),"Truncated blueprint");return t;};
    auto expect=[&](std::string_view what){require(token()==what,"Unexpected blueprint record");};
    auto num=[&](std::uint64_t max){auto n=RegionGraph::number(token());require(n&&*n<=max,"Invalid numeric field");return *n;};
    constexpr auto maxId=std::numeric_limits<std::uint32_t>::max();
    auto coordinate=[&](int limit){
        auto t=token();int v{};auto [end,ec]=std::from_chars(t.data(),t.data()+t.size(),v);
        require(ec==std::errc{}&&end==t.data()+t.size()&&v>=-limit&&v<=limit,"Invalid canvas coordinate");return v;
    };
    expect("MIKOSHI_BLUEPRINT");auto format=num(maxId);require(format==1||format==version,"Unsupported blueprint version");
    RegionGraph staged;NervousGraph stagedIO;
    expect("NEXT");staged.nextId=static_cast<std::uint32_t>(num(maxId));
    expect("REGIONS");auto n=num(512);staged.regions.clear();staged.regions.reserve(static_cast<std::size_t>(n));
    for(std::uint64_t i=0;i<n;++i){
        expect("R");Region r;r.id=static_cast<std::uint32_t>(num(maxId));r.spinal=num(1)!=0;
        r.neurons=num(RegionGraph::maxRegionNeurons);r.internal=num(RegionGraph::maxInternal(r.neurons));r.topology=static_cast<Topology>(num(static_cast<unsigned>(Topology::Count)-1));
        r.name=unhex(token());
        if(format==2)r.position={coordinate(CanvasView::positionLimit),coordinate(CanvasView::positionLimit)};
        else r.position=CanvasView::grid(static_cast<std::size_t>(i));
        r.neuronText=std::to_string(r.neurons);r.internalText=std::to_string(r.internal);staged.regions.push_back(std::move(r));
    }
    expect("PROJECTIONS");n=num(4096);staged.projections.reserve(static_cast<std::size_t>(n));
    for(std::uint64_t i=0;i<n;++i){
        expect("P");Projection p;p.from=static_cast<std::uint32_t>(num(maxId));p.to=static_cast<std::uint32_t>(num(maxId));p.synapses=num(std::numeric_limits<std::uint64_t>::max());
        p.kind=static_cast<ProjectionKind>(num(static_cast<unsigned>(ProjectionKind::Count)-1));p.countText=std::to_string(p.synapses);staged.projections.push_back(std::move(p));
    }
    expect("LINKS");n=num(170);stagedIO.links.reserve(static_cast<std::size_t>(n));
    for(std::uint64_t i=0;i<n;++i){expect("L");auto bus=static_cast<Bus>(num(1));stagedIO.links.push_back({bus,unhex(token())});}
    if(format==2){expect("VIEW");staged.view={coordinate(CanvasView::centerLimit),coordinate(CanvasView::centerLimit),static_cast<int>(num(CanvasView::maxZoom))};}
    expect("END");std::string trailing;require(!(in>>trailing),"Trailing content after END");
    validate(staged,stagedIO);
    target=std::move(staged);targetIO=std::move(stagedIO);
}
}
