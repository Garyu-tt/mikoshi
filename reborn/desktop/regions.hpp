// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <limits>
#include <string>
#include <vector>
namespace reborn {
enum class Topology : unsigned { RandomSparse, SmallWorld, Layered, Lattice, Ring, Count };
inline constexpr std::array topologyNames{"Random sparse","Small world","Layered","Lattice","Ring"};
enum class ProjectionKind : unsigned { RandomSparse, Topographic, OneToOne, Count };
inline constexpr std::array projectionNames{"Random sparse","Topographic","One-to-one"};
struct CanvasPosition {
    int x{},y{};
    bool operator==(const CanvasPosition&)const=default;
};
struct CanvasView {
    static constexpr int positionLimit=32768, centerLimit=65536, minZoom=1, maxZoom=200;
    static constexpr int cardWidth=220, cardHeight=112, pitchX=264, pitchY=156;
    int x{110},y{56},zoom{100};
    bool operator==(const CanvasView&)const=default;
    static constexpr CanvasPosition grid(std::size_t i){
        return {int(i%16)*pitchX,int(i/16)*pitchY};
    }
    static constexpr bool validPosition(CanvasPosition p){
        return p.x>=-positionLimit&&p.x<=positionLimit&&p.y>=-positionLimit&&p.y<=positionLimit;
    }
    bool valid()const{return x>=-centerLimit&&x<=centerLimit&&y>=-centerLimit&&y<=centerLimit&&zoom>=minZoom&&zoom<=maxZoom;}
};
struct Region {
    std::uint32_t id{};
    std::string name;
    bool spinal{};
    std::uint64_t neurons{}, internal{};
    Topology topology{};
    std::string neuronText{"0"}, internalText{"0"};
    CanvasPosition position{};
};
struct Projection {
    std::uint32_t from{},to{};
    std::uint64_t synapses{};
    ProjectionKind kind{};
    std::string countText{"0"};
};
struct RegionGraph {
    static constexpr std::uint64_t suggestedBudget=500000;
    // Blueprint validation only, not an allocation or simulator limit.
    static constexpr std::uint64_t maxRegionNeurons=10000000;
    CanvasView view;
    std::uint32_t nextId{2};
    std::vector<Region> regions{{1,"Spinal cord",true}};
    std::vector<Projection> projections;
    std::optional<std::uint32_t> armed;
    std::string error;
    Region* find(std::uint32_t id) {
        auto i=std::find_if(regions.begin(),regions.end(),[&](const auto& r){return r.id==id;});
        return i==regions.end()?nullptr:&*i;
    }
    const Region* find(std::uint32_t id)const{
        auto i=std::find_if(regions.begin(),regions.end(),[&](const auto& r){return r.id==id;});
        return i==regions.end()?nullptr:&*i;
    }
    std::uint64_t total()const{std::uint64_t n{};for(auto& r:regions)n+=r.neurons;return n;}
    std::optional<std::uint32_t> add() {
        if(nextId==std::numeric_limits<std::uint32_t>::max()){error="Region ID space exhausted";return std::nullopt;}
        if(regions.size()>=512){error="Region limit: 512";return std::nullopt;}
        // At most 512 existing rectangles, each intersects at most four
        // grid slots (16 columns, 160 rows), so a free slot always exists.
        CanvasPosition pos{};
        bool placed=false;
        for(std::size_t i=0;i<2560&&!placed;++i){
            auto candidate=CanvasView::grid(i);
            placed=std::none_of(regions.begin(),regions.end(),[&](const auto& r){
                return candidate.x<r.position.x+CanvasView::cardWidth && r.position.x<candidate.x+CanvasView::cardWidth &&
                       candidate.y<r.position.y+CanvasView::cardHeight && r.position.y<candidate.y+CanvasView::cardHeight;
            });
            if(placed)pos=candidate;
        }
        if(!placed){error="Canvas grid is full";return std::nullopt;}
        auto id=nextId++;regions.push_back({id,"Brain region "+std::to_string(id-1),false});
        regions.back().position=pos;error.clear();return id;
    }
    bool erase(std::uint32_t id){
        auto r=find(id);if(!r||r->spinal)return false;
        std::erase_if(projections,[&](auto& p){return p.from==id||p.to==id;});
        std::erase_if(regions,[&](auto& v){return v.id==id;});
        if(armed==id)armed.reset();
        return true;
    }
    bool reorder(std::uint32_t id,int dir){
        for(std::size_t i=0;i<regions.size();++i)if(regions[i].id==id){
            auto j=static_cast<long>(i)+dir;if(j<0||j>=static_cast<long>(regions.size()))return false;
            std::swap(regions[i],regions[static_cast<std::size_t>(j)]);return true;
        }return false;
    }
    static std::optional<std::uint64_t> number(const std::string& s){
        std::uint64_t n{};auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),n);
        if(s.empty()||ec!=std::errc{}||end!=s.data()+s.size())return std::nullopt;
        return n;
    }
    static std::uint64_t maxInternal(std::uint64_t n){return n?n*(n-1):0;}
    static std::uint64_t capacity(std::uint64_t a,std::uint64_t b,ProjectionKind kind){
        return kind==ProjectionKind::OneToOne?std::min(a,b):a*b;
    }
    bool neurons(std::uint32_t id,const std::string& s){
        auto r=find(id);if(!r)return false;r->neuronText=s;auto value=number(s);
        if(!value||*value>maxRegionNeurons||r->internal>maxInternal(*value)){
            error="Invalid neuron count or existing internal connectivity";return false;
        }
        for(auto& p:projections)if(p.from==id||p.to==id){
            auto a=p.from==id?*value:find(p.from)->neurons,b=p.to==id?*value:find(p.to)->neurons;
            if(p.synapses>capacity(a,b,p.kind)){error="Reduce projection counts before reducing neurons";return false;}
        }
        r->neurons=*value;error.clear();return true;
    }
    bool internal(std::uint32_t id,const std::string& s){
        auto r=find(id);if(!r)return false;r->internalText=s;auto v=number(s);
        if(!v||*v>maxInternal(r->neurons)){error="Internal synapses exceed directed pair capacity";return false;}
        r->internal=*v;error.clear();return true;
    }
    Projection* edge(std::uint32_t from,std::uint32_t to){
        auto i=std::find_if(projections.begin(),projections.end(),[&](auto& p){return p.from==from&&p.to==to;});
        return i==projections.end()?nullptr:&*i;
    }
    bool connect(std::uint32_t from,std::uint32_t to){
        if(!find(from)||!find(to)||from==to||edge(from,to)){error="Choose two different unconnected regions";return false;}
        if(projections.size()>=4096){error="Projection limit: 4096";return false;}
        projections.push_back({from,to});error.clear();return true;
    }
    bool count(std::uint32_t from,std::uint32_t to,const std::string& s){
        auto p=edge(from,to);if(!p)return false;p->countText=s;auto v=number(s);
        if(!v||*v>capacity(find(from)->neurons,find(to)->neurons,p->kind)){error="Projection synapses exceed pair capacity";return false;}
        p->synapses=*v;error.clear();return true;
    }
    bool cycleKind(std::uint32_t from,std::uint32_t to){
        auto p=edge(from,to);if(!p)return false;
        auto kind=static_cast<ProjectionKind>((static_cast<unsigned>(p->kind)+1)%static_cast<unsigned>(ProjectionKind::Count));
        if(p->synapses>capacity(find(from)->neurons,find(to)->neurons,kind)){error="Reduce synapse count before selecting this type";return false;}
        p->kind=kind;error.clear();return true;
    }
    void remove(std::uint32_t from,std::uint32_t to){std::erase_if(projections,[&](auto& p){return p.from==from&&p.to==to;});}
};
}
