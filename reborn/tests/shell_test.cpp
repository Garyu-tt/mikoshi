// SPDX-License-Identifier: GPL-3.0-or-later
#include "../desktop/shell.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
void check(bool condition,const char* failure){if(!condition)throw std::runtime_error(failure);}
std::vector<std::string> roots(const exoui::Surface& s){
    std::vector<std::string> ids;
    for(const auto& node:s.accessibility())if(node.role==exoui::AccessibleRole::NavigationItem)ids.push_back(node.id);
    return ids;
}
int main(){
    try {
        reborn::Shell shell;
        const std::vector<std::string> expected{"home","world","factory","life","system"};
        for(const auto dpi:{96.f,120.f,144.f,192.f})for(const auto width:{160.f,400.f,850.f,1363.f,1920.f}){
            shell.compose(width,936.f,dpi);
            check(roots(shell.surface)==expected,"exact route contract");
            check(!shell.surface.render().ops.empty(),"non-empty scene");
        }
        shell.compose(1363,936);
        check(shell.surface.setFocus("home"),"home focus");
        shell.surface.key(exoui::Key::Down);
        check(shell.active==0,"focus must not navigate");
        shell.surface.key(exoui::Key::Enter);
        check(shell.active==1,"explicit activation");
        for(std::size_t i=0;i<expected.size();++i){
            shell.compose(1363,936);
            check(shell.surface.setFocus(expected[i]),"route focus");
            shell.surface.key(exoui::Key::Enter);
            check(shell.active==i,"route activation");
        }
        shell.compose(1363,936);
        check(shell.surface.setFocus("module-3"),"system module focus");
        shell.surface.key(exoui::Key::Enter);
        check(shell.module==3,"module activation");
        shell.compose(1363,936);
        check(shell.surface.setFocus("home"),"home focus again");
        shell.surface.key(exoui::Key::Enter);
        check(shell.active==0&&shell.module==0,"route resets module safely");
        shell.compose(640,720);
        check(shell.surface.setFocus("context-toggle"),"narrow context toggle");
        shell.surface.key(exoui::Key::Enter);
        check(shell.contextOpen,"context opened");
        shell.compose(640,720);
        check(roots(shell.surface)==expected,"overlay must retain five roots");
        check(shell.surface.setFocus("module-1"),"overlay module focus");
        shell.surface.key(exoui::Key::Enter);
        check(shell.module==1&&!shell.contextOpen,"overlay selection closes pane");
        std::cout<<"PASS: 20 size/DPI layouts, five routes, activation, module switching, responsive context\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
