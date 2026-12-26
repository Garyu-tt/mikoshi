// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell.hpp"
#include <exoui/win32_host.hpp>
#include <shellapi.h>
#include <windowsx.h>
#include <commdlg.h>
#include <fstream>
#include <array>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::optional<std::filesystem::path> chooseBlueprint(HWND owner,bool save,bool connectome=false){
    std::array<wchar_t,32768> path{};
    OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=owner;
    ofn.lpstrFilter=connectome?L"Mikoshi connectome (*.mkc)\0*.mkc\0All files (*.*)\0*.*\0":L"Mikoshi blueprint (*.mkb)\0*.mkb\0All files (*.*)\0*.*\0";
    ofn.lpstrFile=path.data();ofn.nMaxFile=static_cast<DWORD>(path.size());ofn.lpstrDefExt=connectome?L"mkc":L"mkb";
    ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn))){
        if(CommDlgExtendedError())throw std::runtime_error("File dialog failed");
        return std::nullopt;
    }
    return std::filesystem::path(path.data());
}
void writeBlueprint(const std::filesystem::path& path,std::string_view data){
    // Same-directory staging, flush, and atomic replacement. A failed write
    // leaves the previous blueprint alone; remove only our own temp file.
    std::array<wchar_t,MAX_PATH> temp{};
    if(!GetTempFileNameW(path.parent_path().c_str(),L"MKB",0,temp.data()))
        throw std::runtime_error("Cannot stage blueprint beside destination");
    HANDLE f=CreateFileW(temp.data(),GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE){DeleteFileW(temp.data());throw std::runtime_error("Cannot open staged blueprint");}
    DWORD count{};
    const bool written=WriteFile(f,data.data(),static_cast<DWORD>(data.size()),&count,nullptr)&&count==data.size()&&FlushFileBuffers(f);
    CloseHandle(f);
    if(!written||!MoveFileExW(temp.data(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temp.data());throw std::runtime_error("Blueprint save failed; original retained");
    }
}
void writeConnectome(const std::filesystem::path& path,const reborn::archive::Artifact& data,const std::atomic_bool& cancel){
    // The worker writes a bounded streaming archive into a same-directory
    // temp file. Only the explicitly selected destination is replaced.
    reborn::archive::checkCancel(&cancel);
    std::array<wchar_t,MAX_PATH> temp{};
    if(!GetTempFileNameW(path.parent_path().c_str(),L"MKC",0,temp.data()))
        throw std::runtime_error("Cannot stage connectome beside destination");
    try{
        std::ofstream out(std::filesystem::path(temp.data()),std::ios::binary|std::ios::trunc);
        if(!out)throw std::runtime_error("Cannot open staged connectome");
        reborn::archive::encode(out,data,&cancel);
        out.flush();if(!out)throw std::runtime_error("Connectome flush failed");
        out.close();if(!out)throw std::runtime_error("Connectome close failed");
        HANDLE f=CreateFileW(temp.data(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot sync staged connectome");
        const bool synced=FlushFileBuffers(f);CloseHandle(f);
        if(!synced)throw std::runtime_error("Connectome disk sync failed");
        reborn::archive::checkCancel(&cancel);
        if(!MoveFileExW(temp.data(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Connectome export failed; original retained");
    }catch(...){DeleteFileW(temp.data());throw;}
}
std::string readBlueprint(const std::filesystem::path& path){
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("Cannot open blueprint");
    std::string data(reborn::blueprint::maxBytes+1,'\0');
    in.read(data.data(),static_cast<std::streamsize>(data.size()));
    auto count=in.gcount();
    if(in.bad()||count>static_cast<std::streamsize>(reborn::blueprint::maxBytes))throw std::runtime_error("Blueprint read failed or exceeds byte limit");
    data.resize(static_cast<std::size_t>(count));return data;
}
struct App {
    reborn::Shell shell;
    exoui::Win32Host host;
    bool ready{};
    std::filesystem::path capture;
    bool captured{};
    bool clockTimer{};
    int failure{};
    void blueprintActions(HWND hwnd){
        auto& n=shell.nervous;
        shell.generator.onExport=[this,hwnd](reborn::archive::Snapshot snapshot){
            try{
                if(auto path=chooseBlueprint(hwnd,true,true))
                    shell.generator.exportFile(std::move(snapshot),[path=*path](const auto& data,const auto& cancel){writeConnectome(path,data,cancel);});
            }catch(const std::exception& e){shell.generator.status=e.what();}
            InvalidateRect(hwnd,nullptr,FALSE);
        };
        n.onSave=[this,hwnd]{
            auto& g=shell.nervous;
            try{
                auto data=reborn::blueprint::encode(g.regions,g.graph);
                if(auto path=chooseBlueprint(hwnd,true)){writeBlueprint(*path,data);g.fileStatus="Blueprint saved";}
            }catch(const std::exception& e){g.fileStatus=e.what();}
            InvalidateRect(hwnd,nullptr,FALSE);
        };
        n.onLoad=[this,hwnd]{
            auto& g=shell.nervous;
            try{
                if(auto path=chooseBlueprint(hwnd,false)){
                    auto data=readBlueprint(*path);
                    g.replaceBlueprint(data);
                    shell.surface.setScrollOffset("nervous.graph",0);
                    g.fileStatus="Blueprint loaded";
                }
            }catch(const std::exception& e){g.fileStatus=e.what();}
            InvalidateRect(hwnd,nullptr,FALSE);
        };
    }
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
        if(shell.generator.busy())SetTimer(hwnd,1,100,nullptr);else KillTimer(hwnd,1);
        // Scheduler pulses are independent of paint count or navigation.
        const bool wantsClock=shell.scheduler.wantsPulse()||shell.mailbox.active();
        if(wantsClock&&!clockTimer){
            if(SetTimer(hwnd,2,reborn::simulation::pulseMilliseconds,nullptr))clockTimer=true;
            else throw std::runtime_error("Cannot create scheduler timer");
        }else if(!wantsClock&&clockTimer){KillTimer(hwnd,2);clockTimer=false;}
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
            if(msg==WM_TIMER&&w==1){InvalidateRect(hwnd,nullptr,FALSE);return 0;}
            if(msg==WM_TIMER&&w==2){
                if(a->clockTimer){a->shell.mailbox.service(a->shell.scheduler);a->shell.scheduler.pump();}
                if(!a->shell.scheduler.wantsPulse()&&!a->shell.mailbox.active()){KillTimer(hwnd,2);a->clockTimer=false;}
                InvalidateRect(hwnd,nullptr,FALSE);return 0;
            }
            if(msg==WM_SIZE){a->resize(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;}
            if(msg==WM_DPICHANGED){
                auto* r=reinterpret_cast<RECT*>(l);
                SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
                a->resize(hwnd);InvalidateRect(hwnd,nullptr,FALSE);return 0;
            }
            if(msg==WM_PAINT){PAINTSTRUCT ps{};BeginPaint(hwnd,&ps);EndPaint(hwnd,&ps);a->paint(hwnd);return 0;}
            if(msg==WM_CAPTURECHANGED)a->shell.nervous.cancelDrag();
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
                if(msg==WM_MOUSEWHEEL&&graph.canvasMode){
                    POINT q{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
                    if(ScreenToClient(hwnd,&q)&&graph.wheel(q.x/scale,q.y/scale,GET_WHEEL_DELTA_WPARAM(w))){
                        InvalidateRect(hwnd,nullptr,FALSE);return 0;
                    }
                }
                if(msg==WM_KEYDOWN&&w==VK_ESCAPE&&(graph.activeDrag()||(graph.canvasMode&&graph.regions.armed))){
                    graph.cancelDrag();graph.regions.armed.reset();graph.graph.armed.reset();
                    if(GetCapture()==hwnd)ReleaseCapture();
                    InvalidateRect(hwnd,nullptr,FALSE);return 0;
                }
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
    if(argc==3&&(std::wstring_view(argv[1])==L"--capture"||std::wstring_view(argv[1])==L"--capture-nervous"||std::wstring_view(argv[1])==L"--capture-generator")){
        app.capture=std::filesystem::absolute(argv[2]);
        if(std::wstring_view(argv[1])==L"--capture-nervous"){app.shell.active=3;app.shell.module=1;}
        if(std::wstring_view(argv[1])==L"--capture-generator"){app.shell.active=3;app.shell.module=3;}
    }
    else if(argc==4&&std::wstring_view(argv[1])==L"--world-mailbox"){
        // User explicitly supplies a fresh session and trusted existing local
        // directory. Never start a transport or game by default.
        const std::filesystem::path parent(argv[2]);
        std::string digits;
        for(wchar_t c:std::wstring_view(argv[3])){
            if(c<L'0'||c>L'9'){LocalFree(argv);return 1;}
            digits.push_back(static_cast<char>(c));
        }
        auto session=reborn::RegionGraph::number(digits);
        if(!session||!*session||!parent.is_absolute()||
           GetDriveTypeW(parent.root_path().c_str())!=DRIVE_FIXED||
           !app.shell.mailbox.start(app.shell.scheduler,parent,*session)){
            LocalFree(argv);return 1;
        }
        app.shell.active=1;app.shell.module=0;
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
    app.blueprintActions(hwnd);
    app.ready=true;
    try{app.resize(hwnd);}catch(...){DestroyWindow(hwnd);return 4;}
    ShowWindow(hwnd,show);InvalidateRect(hwnd,nullptr,FALSE);
    MSG msg{};int status;
    while((status=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(IsWindow(hwnd)) DestroyWindow(hwnd);
    if(status<0 || (!app.capture.empty()&&!app.captured))return 5;
    return static_cast<int>(msg.wParam);
}
