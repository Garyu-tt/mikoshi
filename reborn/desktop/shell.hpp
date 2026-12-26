// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <exoui/shell.hpp>
#include "nervous.hpp"
#include "generator.hpp"
#include <array>
#include <algorithm>
#include <cstddef>
#include <string_view>
#include <string>

namespace reborn {
struct Section {
    const char* id;
    const char* label;
    exoui::Icon icon;
    std::array<const char*, 4> modules;
    const char* description;
};
inline constexpr std::array sections{
    Section{"home","Home",exoui::Icon::Home,{"Overview","Simulation status","Compute status",nullptr},"No simulation connected"},
    Section{"world","World",exoui::Icon::Globe,{"Minecraft bridge","Physics","Simulation",nullptr},"World engine not connected"},
    Section{"factory","Factory",exoui::Icon::Box,{"Voxel Factory","Mod Studio","Assets",nullptr},"Generators not implemented"},
    Section{"life","Life",exoui::Icon::Network,{"Organism","Nervous system","Engram","Connectome generator"},"No organism or neural runtime connected"},
    Section{"system","System",exoui::Icon::Settings,{"Engines","Plugins","Storage","Compute"},"No engines registered"}
};
static_assert(sections.size()==5);

struct Shell {
    std::size_t active{};
    std::size_t module{};
    bool contextOpen{};
    exoui::Surface surface;
    NervousEditor nervous;
    archive::RuntimeSlot runtime;
    GeneratorPanel generator;
    bool generatorVisible{};
    bool graphVisible{};
    bool onNervous() const { return active==3&&module==1; }

    void compose(float width, float height, float dpi = 96.f) {
        auto layout=exoui::computeShellLayout(width,height,dpi,266.f,false);
        const bool wide=layout.width>850.f;
        layout=exoui::computeShellLayout(width,height,dpi,266.f,wide||contextOpen);
        auto p=exoui::theme();
        // R001 deliberately uses immediate transitions (no animation timer yet).
        p.reducedMotion=true;
        surface.begin(p);
        surface.rect({0,0,layout.width,layout.height},p.base);
        surface.rect(layout.top,p.chrome);
        surface.rect(layout.rail,p.chrome);
        surface.rect(layout.status,p.chrome);
        surface.text({12,0,std::max(0.f,layout.width-110),layout.top.h},"MIKOSHI REBORN",p.typography(16,600));
        if(!wide && layout.width>=180 && layout.top.h>=24) {
            surface.button("context-toggle",{layout.width-100,4,96,layout.top.h-8},
                contextOpen?"Close":"Tools",[this]{contextOpen=!contextOpen;});
        }
        for(std::size_t i=0;i<sections.size();++i)
            surface.nav(sections[i].id,layout.navigation[i],sections[i].label,sections[i].icon,active==i,
                [this,i]{if(active!=i){active=i;module=0;}});
        const auto& section=sections[active];
        graphVisible=!layout.contextOverlay && onNervous();
        generator.poll();
        const bool onGenerator=active==3&&module==3;
        if(!onGenerator&&generatorVisible)generator.leave();
        generatorVisible=onGenerator;
        if(!graphVisible)nervous.cancelDrag();
        if(graphVisible) {
            nervous.compose(surface,p,layout.workspace);
        } else if(onGenerator&&!layout.contextOverlay) {
            generator.compose(surface,p,layout.workspace,nervous.regions,nervous.graph,runtime);
        } else if(!layout.contextOverlay) {
            surface.pushClip(layout.workspace);
            const float x=layout.workspace.x+16, w=std::max(0.f,layout.workspace.w-32);
            surface.text({x,layout.workspace.y+18,w,34},section.label,p.typography(24,600));
            surface.text({x,layout.workspace.y+60,w,28},section.modules[module],p.typography(16,600));
            surface.text({x,layout.workspace.y+98,w,28},section.description,p.typography());
            if(active==0&&runtime.active)surface.text({x,layout.workspace.y+134,w,28},"Structural graph retained: "+std::to_string(runtime.active->graph.size.edges)+" edges (not running)",p.typography());
            surface.popClip();
        }
        if(wide||contextOpen) {
            surface.rect(layout.context,p.surface);
            surface.pushClip(layout.context);
            const float x=layout.context.x+12,w=std::max(0.f,layout.context.w-24);
            surface.text({x,layout.context.y+12,w,24},section.label,p.typography(15,600));
            for(std::size_t i=0;i<section.modules.size()&&section.modules[i];++i) {
                const float y=layout.context.y+44+float(i)*42;
                if(y+36>layout.context.bottom()) break;
                exoui::ButtonOptions opt;opt.style=exoui::ButtonStyle::Context;opt.selected=module==i;
                surface.button("module-"+std::to_string(i),{x,y,w,36},section.modules[i],
                    [this,i,wide]{module=i;if(!wide)contextOpen=false;},opt);
            }
            surface.popClip();
        }
        surface.text({10,layout.status.y,std::max(0.f,layout.width-20),layout.status.h},
            runtime.active?"R001 | Structural graph retained | No active simulation":"R001 | Offline engines | No active simulation",p.typography());
        surface.end();
    }
};
}
