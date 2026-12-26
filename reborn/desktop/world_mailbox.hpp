// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scheduler.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace reborn::world::mailbox {
namespace fs=std::filesystem;
// Owner-selected private local filesystem only. No auto-discovery, remote
// service, authentication claim, or reuse of an existing session directory.
inline fs::path sessionPath(const fs::path& parent,std::uint64_t session){
    if(!session||!parent.is_absolute()||fs::symlink_status(parent).type()!=fs::file_type::directory)
        throw std::runtime_error("Select an existing private local directory");
    return parent/("mk-world-"+std::to_string(session));
}
inline bool existsEntry(const fs::path& p){
    std::error_code ec;
    const auto st=fs::symlink_status(p,ec);
    if(st.type()==fs::file_type::not_found)return false;
    if(ec)throw fs::filesystem_error("Inspect mailbox",p,ec);
    return true;
}
inline void requireDirectory(const fs::path& dir){
    if(fs::symlink_status(dir).type()!=fs::file_type::directory)
        throw std::runtime_error("Mailbox directory unavailable");
}
// One producer and one consumer per fixed slot. Publish a closed 48-byte
// file with an atomic, no-clobber hard link; fail closed on unsupported FS.
// A staging directory created exclusively prevents reuse after a crash.
inline bool publish(const fs::path& dir,const char* slot,const Wire& data){
    requireDirectory(dir);
    const auto final=dir/slot;
    std::error_code ec;
    const auto occupied=fs::symlink_status(final,ec);
    if(occupied.type()!=fs::file_type::not_found){
        if(ec||occupied.type()!=fs::file_type::regular)throw std::runtime_error("Invalid occupied mailbox slot");
        return false; // backpressure, never overwrite
    }
    const auto stage=dir/(std::string(slot)+".stage");
    if(!fs::create_directory(stage))throw std::runtime_error("Stale mailbox staging directory");
    const auto temp=stage/"frame";
    try{
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(data.data()),data.size());
        out.close();
        if(!out)throw std::runtime_error("Mailbox write failed");
        fs::create_hard_link(temp,final); // atomically fails if final exists
        fs::remove(temp);fs::remove(stage);
        return true;
    }catch(...){
        // Remove only the two entries created by this producer, never recurse.
        std::error_code ec;fs::remove(temp,ec);fs::remove(stage,ec);throw;
    }
}
inline std::optional<Wire> receive(const fs::path& dir,const char* slot){
    requireDirectory(dir);
    const auto p=dir/slot;
    if(!existsEntry(p))return {};
    if(fs::symlink_status(p).type()!=fs::file_type::regular||fs::file_size(p)!=wireSize)
        throw std::runtime_error("Invalid mailbox frame entry");
    Wire b{};
    std::ifstream in(p,std::ios::binary);
    in.read(reinterpret_cast<char*>(b.data()),b.size());
    if(in.gcount()!=static_cast<std::streamsize>(b.size())||in.peek()!=std::char_traits<char>::eof()||in.bad())
        throw std::runtime_error("Invalid mailbox frame length");
    in.close();
    if(!fs::remove(p))throw std::runtime_error("Mailbox frame vanished");
    return b;
}
class Host {
public:
    bool active()const{return !dir_.empty();}
    const fs::path& directory()const{return dir_;}
    const std::string& status()const{return status_;}
    bool start(simulation::Scheduler& clock,const fs::path& parent,std::uint64_t session){
        if(active()||clock.wantsPulse()||clock.replaying()||clock.bridgeState()!=Bridge::State::Detached)return false;
        try{
            auto dir=sessionPath(parent,session);
            if(!fs::create_directory(dir))throw std::runtime_error("Session directory already exists; choose a fresh session");
            dir_=std::move(dir);status_="Mailbox created; waiting for Hello";
            if(!clock.authorizeWorld(session))throw std::runtime_error("Scheduler refused session");
            return true;
        }catch(const std::exception&){dir_.clear();status_="Cannot create new local mailbox session";return false;}
    }
    void disconnect(simulation::Scheduler& clock){
        if(active()){clock.detachWorld();dir_.clear();outbound_.reset();status_="Mailbox detached; files retained";}
    }
    // One bounded service pass on the scheduler owner thread. Call only with
    // a trusted local disk; no wait loops and no reads/writes during replay.
    void service(simulation::Scheduler& clock){
        if(!active()||clock.replaying())return;
        if(clock.bridgeState()==Bridge::State::Detached){dir_.clear();outbound_.reset();status_="Mailbox closed by scheduler reset";return;}
        try{
            requireDirectory(dir_);
            // Publish previously staged outbound before accepting any reply.
            if(outbound_){
                if(decode(*outbound_)->kind==Kind::Request&&!clock.wantsPulse())return;
                if(publish(dir_,"host.frame",*outbound_))outbound_.reset();
                else return;
            }
            if(auto b=receive(dir_,"client.frame")){
                if(clock.bridgeState()==Bridge::State::AwaitHello){
                    outbound_=clock.worldHello(*b);
                    if(!outbound_)throw std::runtime_error("Invalid Hello");
                    status_="Hello accepted";
                }else if(!clock.receiveWorld(*b))throw std::runtime_error("Invalid or unexpected Observation");
                else status_="Observation staged";
            }
            if(!outbound_)outbound_=clock.takeWorldRequest();
            if(outbound_&&publish(dir_,"host.frame",*outbound_))outbound_.reset();
        }catch(const std::exception&){
            // Protocol or I/O failure must not switch live ticks silently to
            // clock-only execution. A fresh explicit session is required.
            disconnect(clock);status_="Mailbox I/O or protocol fault; clock paused";
        }
    }
private:
    fs::path dir_;
    std::optional<Wire> outbound_;
    std::string status_="No local session";
};
}
