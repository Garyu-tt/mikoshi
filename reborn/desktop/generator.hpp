// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <exoui/widgets.hpp>
#include "connectome.hpp"
#include <thread>

namespace reborn {
struct GeneratorPanel {
    static constexpr std::uint64_t maxMiB=128; // prototype output cap, not a final runtime limit
    static constexpr std::uint64_t MiB=1024*1024;
    std::string seedText{"42"},budgetText{"64"},status;
    std::optional<connectome::Estimate> estimate;
    std::optional<connectome::Graph> generated;
    struct Job {
        std::atomic_bool cancel{},done{};
        std::optional<connectome::Graph> output;
        std::string error;
    };
    std::shared_ptr<Job> job;
    std::thread worker;
    ~GeneratorPanel(){if(job)job->cancel=true;if(worker.joinable())worker.join();}
    bool busy()const{return bool(job);}
    void reset(){
        if(job)job->cancel=true;
        generated.reset();estimate.reset();status.clear();
    }
    void poll(){
        if(!job||!job->done.load(std::memory_order_acquire))return;
        worker.join();
        if(!job->cancel){
            if(job->output){generated=std::move(job->output);status="Structural graph generated in RAM. No neural simulation.";}
            else status=job->error;
        }
        job.reset();
    }
    void preview(const RegionGraph& regions,const NervousGraph& io){
        if(busy())return;
        reset();
        try{
            estimate=connectome::estimate(regions,io);
            status="Estimate ready. No graph allocated.";
        }catch(const std::exception& e){status=e.what();}
    }
    void build(const RegionGraph& regions,const NervousGraph& io){
        if(busy())return;
        reset();
        try{
            auto seed=RegionGraph::number(seedText),budget=RegionGraph::number(budgetText);
            blueprint::require(seed.has_value(),"Seed must be an unsigned 64-bit integer");
            blueprint::require(budget&&*budget>0&&*budget<=maxMiB,"Memory budget must be 1–128 MiB");
            estimate=connectome::estimate(regions,io);
            blueprint::require(estimate->bytes<=*budget*MiB,"Connectome output exceeds memory budget");
            auto task=std::make_shared<Job>();
            worker=std::thread([task,regions,io,seed=*seed,bytes=*budget*MiB]{
                try{task->output.emplace(connectome::generate(regions,io,seed,bytes,&task->cancel));}
                catch(const std::exception& e){task->error=e.what();}
                task->done.store(true,std::memory_order_release);
            });
            job=std::move(task);status="Generating on background worker…";
        }catch(const std::exception& e){status=e.what();}
    }
    void compose(exoui::Surface& s,const exoui::Theme& theme,exoui::Rect rect,const RegionGraph& regions,const NervousGraph& io){
        s.beginScroll("connectome.panel",rect,382.f);
        const float x=rect.x+16,y=rect.y+12,w=std::max(0.f,rect.w-44.f);
        s.text({x,y,w,30},"Connectome generator",theme.typography(22,600));
        s.text({x,y+34,w,24},"Compile the current nervous system blueprint",theme.typography(13));
        const float half=std::max(0.f,(w-8)/2);
        s.text({x,y+72,half,22},"Reproducible seed",theme.typography(12));
        s.text({x+half+8,y+72,half,22},"Output memory (1–128 MiB)",theme.typography(12));
        exoui::InputOptions opt;opt.maxLength=20;
        s.input("connectome.seed",{x,y+96,half,30},seedText,[this](std::string v){reset();seedText=std::move(v);},opt);
        opt.maxLength=3;
        s.input("connectome.budget",{x+half+8,y+96,half,30},budgetText,[this](std::string v){reset();budgetText=std::move(v);},opt);
        const float third=std::max(0.f,(w-16)/3);
        exoui::ButtonOptions action;action.enabled=!busy();
        s.button("connectome.estimate",{x,y+140,third,32},"Estimate",[this,&regions,&io]{preview(regions,io);},action);
        s.button("connectome.generate",{x+third+8,y+140,third,32},"Generate",[this,&regions,&io]{build(regions,io);},action);
        exoui::ButtonOptions clear;clear.enabled=busy()||generated.has_value()||estimate.has_value()||!status.empty();
        s.button("connectome.clear",{x+2*(third+8),y+140,third,32},busy()?"Cancel":"Clear",[this]{reset();},clear);
        s.card({x,y+186,w,122},true,6);
        const auto e=estimate.value_or(connectome::Estimate{});
        s.text({x+12,y+196,w-24,22},estimate?"Neurons: "+std::to_string(e.neurons):"Neurons: —",theme.typography(14,600));
        s.text({x+12,y+222,w-24,22},estimate?"Directed edges: "+std::to_string(e.edges):"Directed edges: —",theme.typography(14));
        s.text({x+12,y+248,w-24,22},estimate?"Output bytes: "+std::to_string(e.bytes):"Output bytes: —",theme.typography(14));
        s.text({x+12,y+274,w-24,22},generated?"Generated edges: "+std::to_string(generated->size.edges):"No generated graph",theme.typography(14));
        s.text({x,y+318,w,22},busy()&&job->cancel?"Cancelling background generation…":status.empty()?"Estimation allocates no edge array.":status,theme.typography(12));
        s.text({x,y+344,w,22},"Version 1 | Directed, unweighted graph; cleared when leaving.",theme.typography(11));
        s.endScroll();
    }
};
}
