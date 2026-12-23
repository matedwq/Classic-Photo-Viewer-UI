// End-to-end latency of the shipped viewer in a dedicated test directory.
// Time through completion of WM_PAINT. No monitor scan-out or DWM estimates.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <chrono>
#include <iostream>
#include <string>
#include <stdexcept>
#include <filesystem>
using Clock=std::chrono::steady_clock;
double ms(Clock::time_point from){return std::chrono::duration<double,std::milli>(Clock::now()-from).count();}
void check(bool ok,const char* label){if(!ok)throw std::runtime_error(label);}
struct Viewer{
    PROCESS_INFORMATION process{};
    HWND hwnd{};
    ~Viewer(){
        if(!process.hProcess)return;
        if(hwnd)PostMessageW(hwnd,WM_CLOSE,0,0);
        WaitForSingleObject(process.hProcess,5000);
        CloseHandle(process.hThread);CloseHandle(process.hProcess);
    }
    static BOOL CALLBACK find(HWND hwnd,LPARAM context){
        auto& v=*reinterpret_cast<Viewer*>(context);
        DWORD pid=0;
        GetWindowThreadProcessId(hwnd,&pid);
        if(pid==v.process.dwProcessId){
            wchar_t name[128]{};
            GetClassNameW(hwnd,name,128);
            if(std::wstring_view(name)==L"CPVNativeWindow"){v.hwnd=hwnd;return FALSE;}
        }
        return TRUE;
    }
    bool showing(const wchar_t* file){
        wchar_t title[256]{};
        return GetWindowTextW(hwnd,title,256)&&std::wstring_view(title).starts_with(file);
    }
    void send(UINT msg,WPARAM arg=0){
        DWORD_PTR result=0;
        check(SendMessageTimeoutW(hwnd,msg,arg,0,SMTO_BLOCK|SMTO_ABORTIFHUNG,15000,&result)!=0,"Viewer message");
    }
    double frame(Clock::time_point from){
        send(WM_PAINT);
        return ms(from);
    }
    double command(int id,const wchar_t* expected){
        auto start=Clock::now();
        send(WM_COMMAND,id);
        auto elapsed=frame(start);
        check(showing(expected),"Navigation or zoom target");
        return elapsed;
    }
};
int wmain(int argc,wchar_t** argv)try{
    if(argc!=3)return 2;
    Viewer v;
    STARTUPINFOW startup{sizeof(STARTUPINFOW)};
    std::wstring args=L"\""+std::wstring(argv[1])+L"\" \""+std::wstring(argv[2])+L"\"";
    auto begin=Clock::now();
    check(CreateProcessW(argv[1],args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&v.process)!=0,"Start viewer");
    while(ms(begin)<20000){
        if(!v.hwnd)EnumWindows(Viewer::find,reinterpret_cast<LPARAM>(&v));
        if(v.hwnd&&v.showing(L"01.jpg"))break;
        check(WaitForSingleObject(v.process.hProcess,1)==WAIT_TIMEOUT,"Viewer exited");
    }
    check(v.hwnd&&v.showing(L"01.jpg"),"Initial JPEG title");
    const auto decoded=ms(begin),paint=v.frame(begin);
    auto zoom=v.command(105,L"01.jpg");
    auto next=v.command(103,L"02.bmp");
    auto forward=v.command(103,L"03.png");
    auto wrap=v.command(103,L"01.jpg");
    auto previous=v.command(102,L"03.png");
    PROCESS_MEMORY_COUNTERS memory{sizeof(PROCESS_MEMORY_COUNTERS)};
    check(GetProcessMemoryInfo(v.process.hProcess,&memory,sizeof(memory))!=0,"Working set");
    std::cout<<"{\"ready_ms\":"<<decoded<<",\"paint_ms\":"<<paint<<",\"zoom_ms\":"<<zoom
             <<",\"bmp_ms\":"<<next<<",\"png_ms\":"<<forward<<",\"jpeg_wrap_ms\":"<<wrap
             <<",\"back_ms\":"<<previous<<",\"peak_bytes\":"<<memory.PeakWorkingSetSize<<"}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
