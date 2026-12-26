// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/connectome_archive.hpp"
#include <iostream>
#include <sstream>
using namespace reborn;
namespace a=reborn::archive;
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);}
std::string encode(const a::Snapshot& p){std::ostringstream s(std::ios::binary);a::encode(s,*p);return s.str();}
a::Snapshot decode(std::string_view s,std::uint64_t budget=a::maxGraphBytes){std::istringstream in(std::string(s),std::ios::binary);return a::decode(in,budget);}
struct CancelBuffer:std::stringbuf{
    std::atomic_bool& flag;std::size_t written{};
    explicit CancelBuffer(std::atomic_bool& f):flag(f){}
    std::streamsize xsputn(const char* data,std::streamsize n)override{
        auto r=std::stringbuf::xsputn(data,n);written+=static_cast<std::size_t>(r);
        if(written>=64)flag=true;
        return r;
    }
};
struct FailBuffer:std::streambuf{
    std::streamsize xsputn(const char*,std::streamsize)override{return 0;}
};
void repairHash(std::string& s){
    std::uint64_t h=a::checksumStart;a::hashBytes(h,s.data(),s.size()-8);
    for(unsigned i=0;i<8;++i)s[s.size()-8+i]=char(h>>(i*8));
}
int main(){
    try{
        RegionGraph g;NervousGraph io;auto b=g.add().value();
        check(g.neurons(1,"7")&&g.internal(1,"13")&&g.neurons(b,"9")&&g.internal(b,"22")&&g.connect(1,b)&&g.count(1,b,"17"),"fixture");
        g.find(b)->topology=Topology::Lattice;g.find(b)->position={-312,509};g.view={22,15,73};io.toggle(Bus::Motor,"key.W");
        auto e=connectome::estimate(g,io);auto p=a::compile(g,io,0xfedcba9876543210ULL,e.bytes);
        auto bytes=encode(p);auto q=decode(bytes,e.bytes);
        check(q->blueprintText==p->blueprintText&&q->graph.seed==p->graph.seed,"provenance");
        check(encode(q)==bytes,"byte-identical archive");
        check(bytes.size()==48+p->blueprintText.size()+e.regions*20+e.edges*16+8,"portable record length");
        check(static_cast<unsigned char>(bytes[16])==0x10&&static_cast<unsigned char>(bytes[23])==0xfe,"little endian seed");
        a::RuntimeSlot slot;auto raw=p->graph.edges.get();std::weak_ptr<const a::Artifact> weak=p;
        check(slot.adopt(p)&&!p&&slot.active->graph.edges.get()==raw,"move ownership without graph copy");
        check(!slot.adopt(q)&&q,"occupied runtime rejects replacement");
        auto lease=slot.active;slot.release();check(!slot.active&&!weak.expired(),"in-flight export retains graph");
        lease.reset();check(weak.expired(),"release frees unreferenced graph");
        unsigned rejects=0;
        auto reject=[&](const std::string& s,std::uint64_t budget=a::maxGraphBytes){
            bool failed=false;try{decode(s,budget);}catch(const std::exception&){failed=true;}check(failed,"malformed archive accepted");++rejects;
        };
        auto flip=[&](std::size_t offset,bool repair=false){auto s=bytes;s[offset]^=1;if(repair)repairHash(s);reject(s);};
        for(auto offset:{0u,8u,12u,16u,24u,28u,32u,40u})flip(offset,true);
        flip(48,true);flip(48+q->blueprintText.size(),true);flip(48+q->blueprintText.size()+e.regions*20,true);flip(bytes.size()-1);
        reject(bytes+"x");reject(bytes,e.bytes-1);
        for(std::size_t i=0;i<bytes.size();++i)reject(bytes.substr(0,i));
        std::atomic_bool stop{true};bool canceled=false;
        try{std::ostringstream s;a::encode(s,*q,&stop);}catch(const std::exception&){canceled=true;}check(canceled,"cancel write");
        canceled=false;try{std::istringstream s(bytes);a::decode(s,e.bytes,&stop);}catch(const std::exception&){canceled=true;}check(canceled,"cancel read");
        stop=false;CancelBuffer mid(stop);std::ostream midStream(&mid);
        canceled=false;try{a::encode(midStream,*q,&stop);}catch(const std::exception&){canceled=true;}
        check(canceled&&mid.written<bytes.size(),"mid-export cancellation");
        FailBuffer failure;std::ostream failedStream(&failure);
        bool failed=false;try{a::encode(failedStream,*q);}catch(const std::exception&){failed=true;}check(failed,"write failure");
        auto empty=a::compile(RegionGraph{},NervousGraph{},0,1024);check(decode(encode(empty))->graph.size.edges==0,"empty graph");
        std::cout<<"PASS: portable archive v1, deterministic roundtrip, ownership, cancellation, "<<rejects<<" negative cases\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
