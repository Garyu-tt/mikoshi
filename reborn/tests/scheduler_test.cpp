// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/scheduler.hpp"
#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace reborn;
using simulation::Scheduler;
using Result=Scheduler::Result;
using world::Kind;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
world::Wire wire(world::Message m){auto w=world::encode(m);check(bool(w),"encode");return *w;}
int main(){
    try{
        constexpr std::uint64_t session=0x0807060504030201ULL;
        constexpr world::Observation sample{-1,0x12345678,std::numeric_limits<std::int32_t>::min(),3};
        const auto observation=wire({Kind::Observation,session,1,sample});
        const world::Wire golden{
            0x4d,0x4b,0x57,0x42,1,0,4,0,1,0,20,0,1,0,0,0,
            1,2,3,4,5,6,7,8,1,0,0,0,0,0,0,0,
            0xff,0xff,0xff,0xff,0x78,0x56,0x34,0x12,0,0,0,0x80,3,0,0,0};
        check(observation==golden,"exact v1 wire bytes");
        check(world::decode(golden)==world::Message{Kind::Observation,session,1,sample},"golden decode");
        unsigned rejected=0;
        for(std::size_t n=0;n<golden.size();++n){
            check(!world::decode(std::span(golden).first(n)),"truncated frame");++rejected;
        }
        std::vector<std::uint8_t> extra(golden.begin(),golden.end());extra.push_back(0);
        check(!world::decode(extra),"oversized frame");++rejected;
        for(std::size_t i:{0,1,2,3,4,5,7,8,9,10,11,12,13,14,15,44,45,46,47}){
            auto b=golden;b[i]^=0x80;check(!world::decode(b),"invalid protocol/header/flags");++rejected;
        }
        for(unsigned kind=0;kind<=255;++kind){
            if(kind>=1&&kind<=4)continue;
            auto b=golden;b[6]=std::uint8_t(kind);check(!world::decode(b),"unknown kind");++rejected;
        }
        auto bad=golden;std::fill(bad.begin()+16,bad.begin()+24,0);
        check(!world::decode(bad),"zero session");++rejected;
        bad=golden;std::fill(bad.begin()+24,bad.begin()+32,0);
        check(!world::decode(bad),"zero tick");++rejected;
        check(!world::encode({Kind::Hello,session,1,{}})&&!world::encode({Kind::Request,session,0,{}})&&
              !world::encode({Kind::Welcome,session,0,sample})&&!world::encode({Kind::Observation,session,1,{0,0,0,4}}),"invalid encode");
        const auto hello=wire({Kind::Hello,session,0,{}});
        auto badHello=hello;badHello[32]=1;
        check(!world::decode(badHello),"nonzero handshake payload");++rejected;

        Scheduler s;
        check(!s.wantsPulse()&&s.liveTicks()==0&&s.liveDigest()==simulation::initialDigest,"paused by default");
        for(int i=0;i<100;++i)s.pump();
        check(s.liveTicks()==0&&!s.beginReplay(),"idle cannot advance or replay");
        check(s.step()&&s.liveTicks()==1&&!s.wantsPulse(),"manual step");
        check(s.run()&&!s.step()&&!s.reset()&&!s.beginReplay(),"running guards");
        for(int i=0;i<5;++i)check(s.pump()==Result::Advanced,"one pulse");
        s.pause();s.pump();check(s.liveTicks()==6,"pause freezes live clock");
        const auto before=s.liveDigest();
        check(s.beginReplay()&&s.replaying()&&s.replayTicks()==0,"enter replay");
        check(!s.authorizeWorld(session)&&!s.receiveWorld(observation)&&!s.takeWorldRequest(),"replay isolates world");
        check(s.step()&&s.replayTicks()==1&&s.liveTicks()==6,"replay step separate");
        check(s.run(),"run replay");
        for(int i=0;i<10;++i)s.pump();
        check(s.result()==Result::ReplayComplete&&!s.wantsPulse()&&s.replayTicks()==6&&s.replayDigest()==before&&s.liveDigest()==before,"replay exact and stops");
        check(!s.run()&&!s.step()&&!s.reset(),"replay end guards");
        s.endReplay();check(s.step()&&s.liveTicks()==7,"return to live head");
        check(s.reset()&&s.liveTicks()==0&&s.liveDigest()==simulation::initialDigest,"explicit reset");

        // Loopback is a synthetic client using the exact byte-level protocol,
        // not a Minecraft process. Test that no unapproved or stale sample
        // can advance the shared logical clock.
        check(!s.worldHello(hello)&&!s.authorizeWorld(0),"explicit authorization");
        check(s.authorizeWorld(session)&&!s.authorizeWorld(session+1),"authorize once");
        check(s.step()&&s.result()==Result::AwaitHello&&s.liveTicks()==0&&s.stepping(),"wait for versioned hello");
        check(!s.worldHello(wire({Kind::Hello,session+1,0,{}}))&&!s.worldHello(badHello),"bad hello");
        auto welcome=s.worldHello(hello);
        check(welcome&&world::decode(*welcome)==world::Message{Kind::Welcome,session,0,{}}&&!s.worldHello(hello),"welcome once");
        check(s.pump()==Result::AwaitObservation&&s.bridgePending()&&s.liveTicks()==0,"request before tick");
        check(!s.receiveWorld(observation),"must send request before response");
        auto req=s.takeWorldRequest();
        check(req&&world::decode(*req)==world::Message{Kind::Request,session,1,{}}&&!s.takeWorldRequest(),"one outbound request");
        for(int i=0;i<100;++i)check(s.pump()==Result::AwaitObservation,"no phantom ticks");
        check(!s.receiveWorld(wire({Kind::Observation,session+1,1,sample}))&&
              !s.receiveWorld(wire({Kind::Observation,session,2,sample}))&&
              !s.receiveWorld(*req),"wrong session/tick/direction");
        s.pause();check(!s.beginReplay()&&!s.takeWorldRequest(),"paused pending request cannot replay/send");
        check(s.receiveWorld(observation)&&!s.receiveWorld(observation),"stage exactly one reply");
        s.pump();check(s.liveTicks()==0,"paused reply does not advance");
        check(s.step()&&s.liveTicks()==1&&!s.wantsPulse()&&s.record(0)->observation==sample,"step consumes staged reply");
        check(s.run()&&s.pump()==Result::AwaitObservation,"second request");
        s.pause();check(!s.takeWorldRequest()&&!s.beginReplay(),"unsent request held across pause");
        check(s.run(),"resume pending");
        auto next=s.takeWorldRequest();check(next&&world::decode(*next)->tick==2,"next sequence");
        check(!s.receiveWorld(observation),"stale response rejected");
        constexpr world::Observation other{2500,-900,17,0};
        check(s.receiveWorld(wire({Kind::Observation,session,2,other}))&&s.pump()==Result::Advanced,"second valid observation");
        s.pause();check(s.liveTicks()==2&&s.record(1)->observation==other&&s.liveDigest()==0x643443f936e1fd39ULL,"recorded inputs and golden trace digest");
        check(s.beginReplay()&&!s.takeWorldRequest()&&!s.receiveWorld(observation),"replay cannot send or receive");
        check(s.step()&&s.step()&&s.replayDigest()==s.liveDigest()&&s.result()==Result::ReplayComplete,"mixed observed replay");
        s.endReplay();check(s.run()&&s.pump()==Result::AwaitObservation,"third request");
        s.detachWorld();check(!s.wantsPulse()&&!s.bridgePending()&&!s.receiveWorld(observation),"disconnect pauses and drops request");
        check(s.step()&&!s.record(2)->observation&&s.liveDigest()==0xc20970a618ff874eULL,"explicit detached clock step and golden digest");
        check(s.beginReplay()&&s.run(),"mixed offline/live trace");
        for(int i=0;i<4;++i)s.pump();
        check(s.replayTicks()==3&&s.replayDigest()==s.liveDigest(),"mixed trace reproducible");
        s.endReplay();check(s.reset(),"reset trace");

        // Capacity must stop before overwrite; replay retains every record.
        check(s.run(),"capacity run");
        for(std::size_t i=0;i<simulation::historyLimit;++i)s.pump();
        check(s.liveTicks()==simulation::historyLimit&&s.result()==Result::HistoryFull&&!s.wantsPulse(),"bounded history stops");
        check(!s.step()&&!s.run()&&s.record(0)->tick==1&&!s.record(simulation::historyLimit),"no overwrite");
        check(s.beginReplay()&&s.run(),"capacity replay");
        for(std::size_t i=0;i<simulation::historyLimit+20;++i)s.pump();
        check(s.replayTicks()==simulation::historyLimit&&s.replayDigest()==s.liveDigest()&&s.result()==Result::ReplayComplete,"full replay verified");
        s.endReplay();check(s.reset()&&s.liveTicks()==0&&!s.record(0),"reset full history");
        std::cout<<"PASS: scheduler pause/step/run, bounded "<<simulation::historyLimit
                 <<"-tick replay, 2 synthetic world observations, "<<rejected
                 <<" rejected wire frames, session/tick backpressure and replay isolation\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
