// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/world_mailbox.hpp"
#include <chrono>
#include <iostream>
#include <thread>
#include <stdexcept>
using namespace reborn;
namespace fs=std::filesystem;
using world::Kind;
namespace mb=world::mailbox;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
world::Wire wire(world::Message m){auto b=world::encode(m);check(bool(b),"encode");return *b;}
int host(const fs::path& parent,std::uint64_t session){
    simulation::Scheduler clock;mb::Host mailbox;
    check(mailbox.start(clock,parent,session),"host start");
    check(clock.run(),"host run");
    const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(18);
    while(mailbox.active()&&clock.liveTicks()<2&&std::chrono::steady_clock::now()<until){
        mailbox.service(clock);clock.pump();std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(mailbox.active()&&clock.liveTicks()==2,"two cross-process ticks");
    clock.pause();
    check(clock.record(0)->observation==world::Observation{1250,-2000,3500,3},"first external sample");
    check(clock.record(1)->observation==world::Observation{-7,8,9,2},"second external sample");
    check(clock.beginReplay()&&clock.step()&&clock.step()&&clock.liveDigest()==clock.replayDigest(),"external replay");
    clock.endReplay();mailbox.disconnect(clock);
    std::cout<<"PASS: actual separate-process mailbox, two observations, replay\n";return 0;
}
int main(int argc,char** argv){
    try{
        if(argc==4&&std::string(argv[1])=="--host")return host(fs::absolute(argv[2]),std::stoull(argv[3]));
        check(argc==1,"arguments");
        auto root=fs::temp_directory_path()/("mk-mailbox-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        check(fs::create_directory(root),"create private fixture parent");
        struct Cleanup{fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}} cleanup{root};
        simulation::Scheduler clock;mb::Host h;
        check(!h.start(clock,root,0)&&!h.active(),"reject zero session");
        check(!h.start(clock,fs::path("relative"),1),"reject relative parent");
        check(h.start(clock,root,17)&&h.active()&&!h.start(clock,root,18),"explicit fresh session");
        auto dir=h.directory();
        check(dir==root/"mk-world-17","session path");
        auto hello=wire({Kind::Hello,17,0,{}});
        check(mb::publish(dir,"client.frame",hello),"publish hello");
        check(!mb::publish(dir,"client.frame",wire({Kind::Hello,18,0,{}})),"occupied slot cannot overwrite");
        h.service(clock);
        auto welcome=mb::receive(dir,"host.frame");
        check(welcome&&world::decode(*welcome)==world::Message{Kind::Welcome,17,0,{}},"exact welcome, original hello retained");
        check(clock.liveTicks()==0&&!clock.wantsPulse(),"hello while paused no tick");
        check(clock.step(),"step requests");
        h.service(clock);
        auto request=mb::receive(dir,"host.frame");
        check(request&&world::decode(*request)==world::Message{Kind::Request,17,1,{}},"request");
        auto sample=wire({Kind::Observation,17,1,{1250,-2000,3500,3}});
        clock.pause();
        check(mb::publish(dir,"client.frame",sample),"reply during pause");
        h.service(clock);clock.pump();
        check(clock.liveTicks()==0&&clock.step()&&clock.liveTicks()==1,"staged paused reply, one step");
        check(clock.beginReplay(),"replay");
        // A real on-disk frame must remain untouched while replaying.
        check(mb::publish(dir,"client.frame",sample),"stage during replay");
        h.service(clock);check(mb::existsEntry(dir/"client.frame"),"no replay filesystem consume");
        check(clock.step()&&clock.replayDigest()==clock.liveDigest(),"replay verify");
        clock.endReplay();h.service(clock);
        check(!h.active()&&!clock.wantsPulse()&&clock.liveTicks()==1,"stale reply fault pauses, no fallback");
        check(!h.start(clock,root,17),"never reuse existing directory");
        check(h.start(clock,root,18),"new session after failure");
        auto malformed=h.directory()/"client.frame";
        {std::ofstream out(malformed,std::ios::binary);out<<"bad";}
        check(clock.run(),"run before malformed");
        h.service(clock);clock.pump();
        check(!h.active()&&!clock.wantsPulse()&&clock.liveTicks()==1&&fs::exists(malformed),"invalid length pauses and retains invalid entry");
        check(h.start(clock,root,19),"fresh session for bad kind");
        check(mb::publish(h.directory(),"client.frame",wire({Kind::Request,19,1,{}})),"wrong direction frame");
        h.service(clock);check(!h.active()&&!clock.wantsPulse(),"reject wrong direction");
        check(h.start(clock,root,20),"fresh session for reset");
        check(clock.reset(),"reset scheduler");
        h.service(clock);check(!h.active()&&clock.liveTicks()==0,"reset closes mailbox");
        // Hard-link staging is exclusive: leftover stage must not be reused.
        check(h.start(clock,root,21),"fresh stage test");
        fs::create_directory(h.directory()/"client.frame.stage");
        bool rejected=false;
        try{mb::publish(h.directory(),"client.frame",wire({Kind::Hello,21,0,{}}));}catch(const std::exception&){rejected=true;}
        check(rejected&&!fs::exists(h.directory()/"client.frame"),"stale staging rejected");
        h.disconnect(clock);
        // Existing non-regular slot is not opened or removed.
        check(h.start(clock,root,22),"nonregular slot test");
        fs::create_directory(h.directory()/"client.frame");
        h.service(clock);check(!h.active()&&fs::is_directory(root/"mk-world-22"/"client.frame"),"directory slot rejected without deletion");
        check(h.start(clock,root,23),"oversize slot test");
        {std::ofstream out(h.directory()/"client.frame",std::ios::binary);out<<std::string(49,'x');}
        h.service(clock);check(!h.active()&&!clock.wantsPulse(),"oversize rejected");
        std::cout<<"PASS: mailbox explicit sessions, no-clobber/stale staging, paused observation, replay I/O isolation, malformed/stale/oversize/direction faults, reset\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
