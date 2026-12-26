// SPDX-License-Identifier: GPL-3.0-or-later
#include <exoui/shell.hpp>
#include <exoui/win32_host.hpp>
#include <array>
#include <string>
#include <exception>
#include <stdexcept>

namespace {
struct Section { const char* id; const char* label; exoui::Icon icon; const char* description; };
constexpr std::array sections{
    Section{"home","Home",exoui::Icon::Home,"Telemetry | No simulation connected"},
    Section{"world","World",exoui::Icon::Play,"Minecraft bridge | Not implemented"},
    Section{"factory","Factory",exoui::Icon::Monitor,"Voxel Factory / Mod Studio | Not implemented"},
    Section{"life","Life",exoui::Icon::Network,"Organism / Neural Forge | Not implemented"},
    Section{"system","System",exoui::Icon::Settings,"Engines / Storage | Not connected"}
};
static_assert(sections.size()==5);
struct App {
    exoui::Surface surface;
    exoui::Win32Host host;
    size_t active{};
    bool ready{};
    void paint(HWND hwnd) {
        RECT r{}; GetClientRect(hwnd,&r);
        if(r.right<=0 || r.bottom<=0 || !ready) return;
        const float dpi=static_cast<float>(GetDpiForWindow(hwnd));
        auto l=exoui::computeShellLayout(float(r.right),float(r.bottom),dpi,266.f,false);
        auto p=exoui::theme();
        surface.begin(p);
        surface.rect({0,0,l.width,l.height},p.base);
        surface.rect(l.top,p.chrome);
        surface.rect(l.rail,p.chrome);
        surface.rect(l.status,p.chrome);
        surface.text(l.top,"MIKOSHI REBORN",p.typography());
        for(size_t i=0;i<sections.size();++i)
            surface.nav(sections[i].id,l.navigation[i],sections[i].label,sections[i].icon,active==i,
                [this,hwnd,i]{active=i;InvalidateRect(hwnd,nullptr,FALSE);});
        surface.text({l.workspace.x+12,l.workspace.y+12,l.workspace.w>24?l.workspace.w-24:0,32},
                     sections[active].label,p.typography(24.f,600));
        surface.text({l.workspace.x+12,l.workspace.y+56,l.workspace.w>24?l.workspace.w-24:0,32},
                     sections[active].description,p.typography());
        surface.text(l.status,"R001 | Shell candidate | Engines offline",p.typography());
        surface.end();
        host.synchronizeInput(surface);
        if(!host.render(surface.render())) throw std::runtime_error("ExoUI render failed");
    }
};
LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_NCCREATE) {
        auto* cs=reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    try {
        if(msg==WM_DESTROY){if(a){a->ready=false;a->host.detach();}PostQuitMessage(0);return 0;}
        if(a && a->ready){
            if(msg==WM_SIZE){RECT r{};GetClientRect(hwnd,&r);if(!a->host.resize(r.right,r.bottom,float(GetDpiForWindow(hwnd)))) throw std::runtime_error("resize failed");InvalidateRect(hwnd,nullptr,FALSE);return 0;}
            if(msg==WM_DPICHANGED){auto* r=reinterpret_cast<RECT*>(l);SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
            if(msg==WM_PAINT){PAINTSTRUCT ps{};BeginPaint(hwnd,&ps);EndPaint(hwnd,&ps);a->paint(hwnd);return 0;}
            LRESULT result{};if(a->host.handleMessage(msg,w,l,a->surface,result)){InvalidateRect(hwnd,nullptr,FALSE);return result;}
        }
    } catch(...) {PostQuitMessage(1);return 0;}
    return DefWindowProcW(hwnd,msg,w,l);
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int show){
    App app;
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"MikoshiReborn";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"Mikoshi Reborn",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1363,936,nullptr,nullptr,instance,&app);
    if(!hwnd) return 2;
    if(!app.host.attach(hwnd)){DestroyWindow(hwnd);return 3;}
    app.ready=true;
    ShowWindow(hwnd,show);InvalidateRect(hwnd,nullptr,FALSE);
    MSG msg{};int status;
    while((status=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(IsWindow(hwnd)) DestroyWindow(hwnd);
    return status<0?4:static_cast<int>(msg.wParam);
}
