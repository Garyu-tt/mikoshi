// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::world {
// Transport-neutral, fixed-size local protocol. The host must authorize the
// actual peer separately; a session value correlates messages, not credentials.
inline constexpr std::uint16_t protocolVersion=1;
inline constexpr std::size_t wireSize=48;
using Wire=std::array<std::uint8_t,wireSize>;
enum class Kind:std::uint8_t { Hello=1,Welcome=2,Request=3,Observation=4 };
struct Observation {
    std::int32_t x{},y{},z{}; // milliblocks, client-local position
    std::uint32_t flags{};   // bit 0 grounded, bit 1 alive
    bool operator==(const Observation&)const=default;
};
struct Message {
    Kind kind{};
    std::uint64_t session{},tick{};
    Observation data{};
    bool operator==(const Message&)const=default;
};
inline bool valid(const Message& m){
    if(!m.session)return false;
    switch(m.kind){
    case Kind::Hello:case Kind::Welcome:return !m.tick&&m.data==Observation{};
    case Kind::Request:return m.tick&&m.data==Observation{};
    case Kind::Observation:return m.tick&&!(m.data.flags&~std::uint32_t(3));
    default:return false;
    }
}
inline std::optional<Wire> encode(const Message& m){
    if(!valid(m))return std::nullopt;
    Wire b{};b[0]='M';b[1]='K';b[2]='W';b[3]='B';
    auto put=[&](std::size_t i,std::uint64_t v,std::size_t n){
        for(std::size_t j=0;j<n;++j)b[i+j]=std::uint8_t(v>>(8*j));
    };
    put(4,protocolVersion,2);b[6]=std::uint8_t(m.kind);
    put(8,1,2);put(10,20,2);put(12,1,2);
    put(16,m.session,8);put(24,m.tick,8);
    put(32,std::bit_cast<std::uint32_t>(m.data.x),4);
    put(36,std::bit_cast<std::uint32_t>(m.data.y),4);
    put(40,std::bit_cast<std::uint32_t>(m.data.z),4);
    put(44,m.data.flags,4);
    return b;
}
inline std::optional<Message> decode(std::span<const std::uint8_t> b){
    if(b.size()!=wireSize||b[0]!='M'||b[1]!='K'||b[2]!='W'||b[3]!='B')return std::nullopt;
    auto get=[&](std::size_t i,std::size_t n){
        std::uint64_t v{};for(std::size_t j=0;j<n;++j)v|=std::uint64_t(b[i+j])<<(8*j);return v;
    };
    if(get(4,2)!=protocolVersion||b[7]||get(8,2)!=1||get(10,2)!=20||get(12,2)!=1||get(14,2))return std::nullopt;
    Message m{Kind(b[6]),get(16,8),get(24,8),
        {std::bit_cast<std::int32_t>(std::uint32_t(get(32,4))),
         std::bit_cast<std::int32_t>(std::uint32_t(get(36,4))),
         std::bit_cast<std::int32_t>(std::uint32_t(get(40,4))),std::uint32_t(get(44,4))}};
    return valid(m)?std::optional<Message>{m}:std::nullopt;
}
class Bridge {
public:
    enum class State { Detached,AwaitHello,Ready };
    State state()const{return state_;}
    bool pending()const{return pending_!=0;}
    bool hasObservation()const{return sample_.has_value();}
    // Only a separately authorized local adapter may call this. Never auto-
    // discover clients or attach to an existing game without authorization.
    bool authorize(std::uint64_t session){
        if(state_!=State::Detached||!session)return false;
        session_=session;state_=State::AwaitHello;return true;
    }
    std::optional<Wire> hello(std::span<const std::uint8_t> wire){
        auto m=decode(wire);
        if(state_!=State::AwaitHello||!m||m->kind!=Kind::Hello||m->session!=session_)return {};
        state_=State::Ready;
        return encode({Kind::Welcome,session_,0,{}});
    }
    bool request(std::uint64_t tick){
        if(state_!=State::Ready||pending_||!tick||tick<=last_)return false;
        outbound_=encode({Kind::Request,session_,tick,{}});pending_=tick;sent_=false;return true;
    }
    std::optional<Wire> takeRequest(){
        if(!outbound_)return {};
        auto r=outbound_;outbound_.reset();sent_=true;return r;
    }
    bool receive(std::span<const std::uint8_t> wire){
        auto m=decode(wire);
        if(state_!=State::Ready||!sent_||!pending_||sample_||!m||
           m->kind!=Kind::Observation||m->session!=session_||m->tick!=pending_)return false;
        sample_=m->data;return true;
    }
    std::optional<Observation> consume(std::uint64_t tick){
        if(!sample_||tick!=pending_)return {};
        auto value=sample_;sample_.reset();last_=pending_;pending_=0;sent_=false;return value;
    }
    void detach(){*this=Bridge{};}
private:
    State state_{State::Detached};
    std::uint64_t session_{},pending_{},last_{};
    bool sent_{};
    std::optional<Wire> outbound_;
    std::optional<Observation> sample_;
};
}
