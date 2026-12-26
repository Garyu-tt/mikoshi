// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_bridge.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace reborn::simulation {
// R001 common logical clock. No neuron state, game physics, device injection
// or execution of a retained structural graph. One bounded record per tick.
inline constexpr std::size_t historyLimit=4096;
inline constexpr unsigned pulseMilliseconds=50;
inline constexpr std::uint64_t initialDigest=14695981039346656037ULL;
struct Frame {
    std::uint64_t tick{};
    std::optional<world::Observation> observation;
    std::uint64_t digest{};
    bool operator==(const Frame&)const=default;
};
static_assert(sizeof(Frame)*historyLimit<=256*1024);
// Reference trace kernel. Integer-only, canonical field order, no dependence
// on host wall time, layout or memory addresses. Not a neural/physics model.
inline std::uint64_t trace(std::uint64_t h,std::uint64_t tick,const std::optional<world::Observation>& sample){
    auto add=[&](std::uint64_t v,unsigned bytes){
        for(unsigned i=0;i<bytes;++i){h^=(v>>(8*i))&255;h*=1099511628211ULL;}
    };
    add(tick,8);add(sample.has_value(),1);
    if(sample){
        add(std::bit_cast<std::uint32_t>(sample->x),4);
        add(std::bit_cast<std::uint32_t>(sample->y),4);
        add(std::bit_cast<std::uint32_t>(sample->z),4);add(sample->flags,4);
    }
    return h;
}
class Scheduler {
public:
    enum class Result { Idle,Advanced,AwaitHello,AwaitObservation,HistoryFull,ReplayComplete,ReplayMismatch };
    bool running()const{return running_;}
    bool replaying()const{return replay_;}
    bool stepping()const{return single_;}
    bool wantsPulse()const{return running_||single_;}
    std::size_t liveTicks()const{return size_;}
    std::size_t replayTicks()const{return cursor_;}
    std::uint64_t liveDigest()const{return liveDigest_;}
    std::uint64_t replayDigest()const{return replayDigest_;}
    const Frame* record(std::size_t index)const{return index<size_?&history_[index]:nullptr;}
    Result result()const{return result_;}
    world::Bridge::State bridgeState()const{return bridge_.state();}
    bool bridgePending()const{return bridge_.pending();}
    bool canRun()const{return !wantsPulse()&&(replay_?cursor_<size_:size_<historyLimit);}
    bool canReplay()const{return !wantsPulse()&&!replay_&&size_&&!bridge_.pending();}
    bool run(){if(!canRun())return false;running_=true;result_=Result::Idle;return true;}
    void pause(){running_=single_=false;}
    bool step(){
        if(!canRun())return false;
        single_=true;pump();return true;
    }
    bool beginReplay(){
        if(!canReplay())return false;
        replay_=true;cursor_=0;replayDigest_=initialDigest;result_=Result::Idle;return true;
    }
    void endReplay(){if(replay_){pause();replay_=false;result_=Result::Idle;}}
    bool reset(){
        if(wantsPulse()||replay_)return false;
        bridge_.detach();size_=cursor_=0;liveDigest_=replayDigest_=initialDigest;result_=Result::Idle;return true;
    }
    // Called exclusively from the scheduler owner thread. A future local
    // transport must marshal frames to that thread; no callbacks under locks.
    bool authorizeWorld(std::uint64_t session){return !wantsPulse()&&!replay_&&bridge_.authorize(session);}
    std::optional<world::Wire> worldHello(std::span<const std::uint8_t> b){return replay_?std::nullopt:bridge_.hello(b);}
    std::optional<world::Wire> takeWorldRequest(){return replay_||!wantsPulse()?std::nullopt:bridge_.takeRequest();}
    bool receiveWorld(std::span<const std::uint8_t> b){return !replay_&&bridge_.receive(b);}
    void detachWorld(){pause();bridge_.detach();result_=Result::Idle;}
    // Caller supplies pulses, at most one logical tick per call, no catch-up.
    Result pump(){
        if(!wantsPulse())return result_;
        if(replay_){
            if(cursor_>=size_)return stop(Result::ReplayComplete);
            const auto& f=history_[cursor_];
            const auto digest=trace(replayDigest_,cursor_+1,f.observation);
            if(f.tick!=cursor_+1||digest!=f.digest)return stop(Result::ReplayMismatch);
            replayDigest_=digest;++cursor_;single_=false;
            if(cursor_==size_)return stop(Result::ReplayComplete);
            return result_=Result::Advanced;
        }
        if(size_>=historyLimit)return stop(Result::HistoryFull);
        const std::uint64_t tick=size_+1;
        std::optional<world::Observation> observation;
        if(bridge_.state()==world::Bridge::State::AwaitHello)return result_=Result::AwaitHello;
        if(bridge_.state()==world::Bridge::State::Ready){
            if(!bridge_.pending())bridge_.request(tick);
            observation=bridge_.consume(tick);
            if(!observation)return result_=Result::AwaitObservation;
        }
        liveDigest_=trace(liveDigest_,tick,observation);
        history_[size_++]={tick,observation,liveDigest_};
        single_=false;
        if(size_==historyLimit)return stop(Result::HistoryFull);
        return result_=Result::Advanced;
    }
    std::string_view status()const{
        switch(result_){
        case Result::AwaitHello:return "Waiting for authorized client hello";
        case Result::AwaitObservation:return "Waiting for matching observation";
        case Result::HistoryFull:return "History full; replay or reset";
        case Result::ReplayComplete:return "Replay verified to end";
        case Result::ReplayMismatch:return "Replay mismatch; stopped";
        default:return replay_?"Replay trace (no world I/O)":"Logical clock only (no neural/physics engine)";
        }
    }
private:
    Result stop(Result value){pause();return result_=value;}
    std::array<Frame,historyLimit> history_{};
    std::size_t size_{},cursor_{};
    std::uint64_t liveDigest_{initialDigest},replayDigest_{initialDigest};
    bool running_{},single_{},replay_{};
    Result result_{Result::Idle};
    world::Bridge bridge_;
};
}
