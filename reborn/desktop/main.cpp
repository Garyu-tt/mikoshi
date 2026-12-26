// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell.hpp"
#include <exoui/win32_host.hpp>
#include <shellapi.h>
#include <windowsx.h>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct App {
    reborn::Shell shell;
    exoui::Win32Host host;
    bool ready{};
    std::filesystem::path capture;
    bool captured{};
    int failure{};
    void resize(HWND hwnd) {
        RECT r{}; GetClientRect(hwnd,&r);
        std::string error;
        if(!host.resize(r.right,r.bottom,float(GetDpiForWindow(hwnd)),&error))
            throw std::runtime_error(error);
    }
    void paint(HWND hwnd) {
        RECT r{}; GetClientRect(hwnd,&r);
        if(r.right<=0 || r.bottom<=0 || !ready) return;
        shell.compose(float(r.right),float(r.bottom),float(GetDpiForWindow(hwnd)));
        host.synchronizeInput(shell.surface);
        std::string error;
        if(!host.render(shell.surface.render(),&error)) throw std::runtime_error(error);
        if(!capture.empty()&&!captured&&host.diagnostics().lastFramePresented){
            if(!host.capture(capture,&error))throw std::runtime_error(error);
            captured=true; PostMessageW(hwnd,WM_CLOSE,0,0);
        }
    }
};
LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_NCCREATE) {
        auto* cs=reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    try {
        if(msg==WM_DESTROY){if(a){a->ready=false;a->host.detach();}PostQuitMessage(a?a->failure:0);return 0;}
        if(a && a->ready){
            if(msg==WM_SIZE){a->resize(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;}
            if(msg==WM_DPICHANGED){
                auto* r=reinterpret_cast<RECT*>(l);
                SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
                a->resize(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;
            }
            if(msg==WM_PAINT){PAINTSTRUCT ps{};BeginPaint(hwnd,&ps);EndPaint(hwnd,&ps);a->paint(hwnd);return 0;}
            if(a->shell.graphVisible){
                auto& graph=a->shell.nervous;
                const float scale=float(GetDpiForWindow(hwnd))/96.f;
                if(msg==WM_LBUTTONDOWN&&graph.beginDrag(GET_X_LPARAM(l)/scale,GET_Y_LPARAM(l)/scale)){
                    SetCapture(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;
                }
                if(msg==WM_MOUSEMOVE&&graph.moveDrag(GET_X_LPARAM(l)/scale,GET_Y_LPARAM(l)/scale)){
                    InvalidateRect(hwnd,nullptr,FALSE);return 0;
                }
                if(msg==WM_LBUTTONUP&&graph.endDrag(GET_X_LPARAM(l)/scale,GET_Y_LPARAM(l)/scale)){
                    if(GetCapture()==hwnd)ReleaseCapture();
                    InvalidateRect(hwnd,nullptr,FALSE);return 0;
                }
                if(msg==WM_CAPTURECHANGED){graph.cancelDrag();InvalidateRect(hwnd,nullptr,FALSE);}
            }
            LRESULT result{};
            if(a->host.handleMessage(msg,w,l,a->shell.surface,result)){
                InvalidateRect(hwnd,nullptr,FALSE);return result;
            }
        }
    } catch(const std::exception& e) {
        OutputDebugStringA(e.what());
        if(a)a->failure=1;
        PostMessageW(hwnd,WM_CLOSE,0,0);
        return 0;
    } catch(...) {
        if(a)a->failure=1;
        PostMessageW(hwnd,WM_CLOSE,0,0);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int show){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    App app;
    int argc{};
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv) return 1;
    if(argc==3&&(std::wstring_view(argv[1])==L"--capture"||std::wstring_view(argv[1])==L"--capture-nervous")){
        app.capture=std::filesystem::absolute(argv[2]);
        if(std::wstring_view(argv[1])==L"--capture-nervous"){app.shell.active=3;app.shell.module=1;}
    }
    else if(argc!=1){LocalFree(argv);return 1;}
    LocalFree(argv);
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;
    wc.lpszClassName=L"MikoshiReborn";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"Mikoshi Reborn",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1363,936,nullptr,nullptr,instance,&app);
    if(!hwnd) return 2;
    std::string error;
    if(!app.host.attach(hwnd,{},&error)){OutputDebugStringA(error.c_str());DestroyWindow(hwnd);return 3;}
    app.ready=true;
    try{app.resize(hwnd);}catch(...){DestroyWindow(hwnd);return 4;}
    ShowWindow(hwnd,show);InvalidateRect(hwnd,nullptr,FALSE);
    MSG msg{};int status;
    while((status=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(IsWindow(hwnd)) DestroyWindow(hwnd);
    if(status<0 || (!app.capture.empty()&&!app.captured))return 5;
    return static_cast<int>(msg.wParam);
}
