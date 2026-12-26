// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace reborn {
enum class Bus { Motor, Sensory };
struct Port { std::string id, label; };
struct Link { Bus bus; std::string port; };
struct NervousGraph {
    std::optional<Bus> armed;
    std::vector<Link> links;
    std::string error;
    std::array<std::vector<Port>,3> ports;
    NervousGraph() {
        auto add=[&](std::size_t device,std::string prefix,std::initializer_list<const char*> names){
            for(auto name:names)ports[device].push_back({prefix+name,name});
        };
        add(0,"key.",{"Esc","1","2","3","4","5","6","7","8","9","0","Back",
            "Tab","Q","W","E","R","T","Y","U","I","O","P","Enter",
            "Caps","A","S","D","F","G","H","J","K","L",
            "Shift","Z","X","C","V","B","N","M",",",".","/",
            "Ctrl","Alt","Space","Left","Down","Up","Right"});
        add(1,"mouse.",{"LMB","MMB","RMB","Wheel +","Wheel -","X+","X-","Y+","Y-"});
        add(2,"pad.",{"LT","RT","LB","RB","D↑","D←","D↓","D→","Y","X","A","B",
            "L↑","L←","L↓","L→","R↑","R←","R↓","R→","L3","R3","Start","Back"});
    }
    bool exists(const std::string& id)const {
        for(const auto& dev:ports)for(const auto& p:dev)if(p.id==id)return true;
        return false;
    }
    bool connected(Bus b,const std::string& id)const {
        return std::any_of(links.begin(),links.end(),[&](const Link& l){return l.bus==b&&l.port==id;});
    }
    bool toggle(Bus b,const std::string& id){
        if(!exists(id))return false;
        auto it=std::find_if(links.begin(),links.end(),[&](const Link& l){return l.bus==b&&l.port==id;});
        if(it==links.end())links.push_back({b,id});else links.erase(it);
        return true;
    }
    void activate(const std::string& id){
        if(!armed){error="Select a spinal Motor or Sensory socket first.";return;}
        toggle(*armed,id);error.clear();
    }
};

}
