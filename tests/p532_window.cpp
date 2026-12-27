// Black-box exercise of the shipped viewer. Run on an isolated Windows CI machine.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#include <windows.h>
#include <commctrl.h>
#include <chrono>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "benchmark_ids.h"
namespace fs=std::filesystem;
using namespace std::chrono_literals;
using Clock=std::chrono::steady_clock;
void require(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
template<class F> void until(F fn,const char* error,int seconds=20){
    auto end=Clock::now()+std::chrono::seconds(seconds);
    do{
        if(fn())return;
        Sleep(40);
    }while(Clock::now()<end);
    throw std::runtime_error(error);
}
struct App {
    PROCESS_INFORMATION pi{};
    HWND main{},dialog{};
    ~App(){
        if(dialog&&IsWindow(dialog))PostMessageW(dialog,WM_CLOSE,0,0);
        if(main)PostMessageW(main,WM_CLOSE,0,0);
        if(pi.hProcess){WaitForSingleObject(pi.hProcess,10000);CloseHandle(pi.hProcess);CloseHandle(pi.hThread);}
    }
    void discover(){
        EnumWindows([](HWND w,LPARAM param)->BOOL{
            auto& app=*reinterpret_cast<App*>(param);
            DWORD pid=0;
            GetWindowThreadProcessId(w,&pid);
            if(pid==app.pi.dwProcessId&&IsWindowVisible(w)){
                wchar_t name[128]{},title[256]{};
                GetClassNameW(w,name,128);
                GetWindowTextW(w,title,256);
                if(std::wstring_view(name)==L"CPVNativeWindow")app.main=w;
                if(std::wstring_view(title)==L"Classic Photo Benchmark")app.dialog=w;
            }
            return TRUE;
        },reinterpret_cast<LPARAM>(this));
    }
    HWND item(int id){
        auto win=GetDlgItem(dialog,id);
        require(win!=nullptr,"Control missing");
        return win;
    }
    LRESULT send(int id,UINT msg,WPARAM a=0,LPARAM b=0){
        DWORD_PTR result{};
        require(SendMessageTimeoutW(id?item(id):dialog,msg,a,b,SMTO_BLOCK|SMTO_ABORTIFHUNG,12000,&result)!=0,"Dialog unresponsive");
        return LRESULT(result);
    }
    std::wstring text(int id){
        wchar_t s[512]{};
        send(id,WM_GETTEXT,512,reinterpret_cast<LPARAM>(s));return s;
    }
    void click(int id){require(IsWindowEnabled(item(id)),"Command unavailable");send(id,BM_CLICK);}
    void select(int id,int pos){
        require(send(id,CB_SETCURSEL,pos)!=CB_ERR,"Select");
        send(0,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),reinterpret_cast<LPARAM>(item(id)));
    }
    void idle(int seconds=20){
        until([&]{return IsWindowEnabled(item(ID_BENCH_RUN));},"Job timed out",seconds);
        std::wcout<<text(ID_BENCH_STATUS)<<std::endl;
    }
    void open(bool keyboard){
        dialog=nullptr;
        if(keyboard)PostMessageW(main,WM_KEYDOWN,VK_F9,1);
        else PostMessageW(main,WM_COMMAND,119,0);
        until([&]{discover();return dialog!=nullptr;},"Benchmark missing");
        until([&]{return GetDlgItem(dialog,ID_BENCH_MODE)!=nullptr;},"Missing mode control");
        require(send(ID_BENCH_MODE,CB_GETCOUNT)==4,"Expected four modes");
        require(send(ID_BENCH_MODE,CB_GETCURSEL)==0,"Expected Standard");
        require(!IsWindowEnabled(item(ID_BENCH_SAVE))&&!IsWindowEnabled(item(ID_BENCH_STOP)),"Initial command state");
        RECT outer{};
        GetClientRect(dialog,&outer);
        for(int i=ID_BENCH_MACHINE;i<=ID_BENCH_FIRST+9;i++){
            if(i>ID_BENCH_ANIM&&i<ID_BENCH_FIRST)continue;
            RECT rect{};
            GetWindowRect(item(i),&rect);
            MapWindowPoints(nullptr,dialog,reinterpret_cast<LPPOINT>(&rect),2);
            require(rect.left>=0&&rect.top>=0&&rect.right<=outer.right&&rect.bottom<=outer.bottom,"Clipped control");
        }
    }
    void screenshot(const wchar_t* file){
        RECT r{};GetClientRect(dialog,&r);
        BITMAPINFO info{};
        auto& h=info.bmiHeader;
        h.biSize=sizeof(h);h.biWidth=r.right;h.biHeight=-r.bottom;h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        auto dc=CreateCompatibleDC(nullptr);
        void* image=nullptr;
        auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&image,nullptr,0);
        require(bitmap&&image,"Capture bitmap");
        auto old=SelectObject(dc,bitmap);
        BOOL printed=PrintWindow(dialog,dc,PW_CLIENTONLY);
        GdiFlush();
        BITMAPFILEHEADER fh{};
        fh.bfType=0x4d42;fh.bfOffBits=sizeof(fh)+sizeof(h);fh.bfSize=fh.bfOffBits+4*r.right*r.bottom;
        std::ofstream out(file,std::ios::binary);
        out.write(reinterpret_cast<char*>(&fh),sizeof(fh)).write(reinterpret_cast<char*>(&h),sizeof(h))
           .write(static_cast<char*>(image),4*r.right*r.bottom);
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
        require(printed&&out.good(),"Capture failed");
    }
};
// Only look for a common file dialog owned by this viewer on the test desktop.
// Use the file name edit and Windows' default action just as a user would.
void choose(App& a,int id,const fs::path& path){
    require(IsWindowEnabled(a.item(id)),"File command disabled");
    const auto before=a.text(ID_BENCH_STATUS);
    PostMessageW(a.dialog,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(a.item(id)));
    struct Search {
        HWND dialog,main,picker{},edit{},fallback{};
        DWORD pid{};
        bool log=false;
    } state{a.dialog,a.main};
    state.pid=a.pi.dwProcessId;
    auto& picker=state.picker;
    auto& edit=state.edit;
    auto started=Clock::now();
    bool logged=false;
    until([&]{
        picker=nullptr;
        edit=state.fallback=nullptr;
        state.log=!logged&&Clock::now()-started>2s;
        logged|=state.log;
        EnumWindows([](HWND w,LPARAM data)->BOOL{
            auto& st=*reinterpret_cast<Search*>(data);
            DWORD pid=0;
            GetWindowThreadProcessId(w,&pid);
            if(pid!=st.pid||!IsWindowVisible(w))return TRUE;
            wchar_t name[64]{};
            GetClassNameW(w,name,64);
            if(st.log)std::wcout<<L"Top "<<name<<L" enabled "<<IsWindowEnabled(w)<<std::endl;
            if(w==st.dialog||w==st.main||!IsWindowEnabled(w)||lstrcmpiW(name,L"#32770"))return TRUE;
            st.picker=w;
            return FALSE;
        },reinterpret_cast<LPARAM>(&state));
        if(!picker)return false;
        EnumChildWindows(picker,[](HWND w,LPARAM data)->BOOL{
            auto& st=*reinterpret_cast<Search*>(data);
            if(!IsWindowVisible(w)||!IsWindowEnabled(w))return TRUE;
            wchar_t name[64]{},parent[64]{};
            GetClassNameW(w,name,64);
            GetClassNameW(GetParent(w),parent,64);
            if(st.log)std::wcout<<L"Control "<<name<<L" "<<GetDlgCtrlID(w)<<L" parent "<<parent<<L" "<<GetDlgCtrlID(GetParent(w))<<std::endl;
            if(lstrcmpiW(name,L"Edit")!=0)return TRUE;
            bool filename=GetDlgCtrlID(w)==0x480;
            for(auto ancestor=GetParent(w);ancestor&&ancestor!=st.picker;ancestor=GetParent(ancestor))
                filename|=GetDlgCtrlID(ancestor)==0x47c||GetDlgCtrlID(ancestor)==0x480;
            if(filename)st.edit=w;
            else if(!lstrcmpiW(parent,L"ComboBox"))st.fallback=w;
            return TRUE;
        },reinterpret_cast<LPARAM>(&state));
        GUITHREADINFO gui{sizeof(gui)};
        if(!edit&&GetGUIThreadInfo(GetWindowThreadProcessId(picker,nullptr),&gui)&&IsChild(picker,gui.hwndFocus)){
            wchar_t name[64]{};
            GetClassNameW(gui.hwndFocus,name,64);
            if(!lstrcmpiW(name,L"Edit"))edit=gui.hwndFocus;
        }
        if(!edit)edit=state.fallback;
        return edit&&GetDlgItem(picker,IDOK)&&Clock::now()-started>500ms;
    },"File name edit unavailable");
    const auto full=fs::absolute(path);
    DWORD_PTR result=0;
    require(SendMessageTimeoutW(edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(full.c_str()),
        SMTO_BLOCK|SMTO_ABORTIFHUNG,10000,&result)&&result,"Failed to set filename");
    until([&]{return IsWindowEnabled(GetDlgItem(picker,IDOK));},"File dialog OK disabled");
    PostMessageW(GetDlgItem(picker,IDOK),BM_CLICK,0,0);
    until([&]{return !IsWindow(picker)&&IsWindowEnabled(a.dialog);},"File dialog stayed open");
    // The system re-enables the owner before the file API returns to the
    // handler. Wait for its postcondition, not the already-enabled Run button.
    if(id==ID_BENCH_SAVE){
        until([&]{return fs::is_regular_file(full)&&a.text(ID_BENCH_STATUS)==L"Report saved.";},
              "Report was not published");
    }else{
        until([&]{return a.text(ID_BENCH_STATUS)!=before;},"Comparison did not finish");
    }
    a.idle();
}
void reports(App& a){
    for(auto file:{"standard.json","standard.txt","standard.csv"}){
        require(!fs::exists(file),"Report already exists");
        choose(a,ID_BENCH_SAVE,file);
        require(fs::is_regular_file(file)&&fs::file_size(file)>1024,"Missing report");
        std::ifstream stream(file,std::ios::binary);
        std::string s(std::istreambuf_iterator<char>(stream),{});
        require(s.find("GPix/s")!=s.npos&&s.find("FPS")==s.npos&&s.find("thumb/s")==s.npos,"Missing rates");
    }
    choose(a,ID_BENCH_COMPARE,"standard.json");
    require(a.text(ID_BENCH_STATUS).starts_with(L"Previous: "),"Compare failed");
    std::ofstream("incomplete.json")<<"{\"schema\":1,";
    choose(a,ID_BENCH_COMPARE,"incomplete.json");
    require(a.text(ID_BENCH_STATUS).starts_with(L"Choose a completed"),"Accepted broken JSON");
    std::cout<<"File dialogs, three report formats, comparison and invalid JSON PASS\n";
}
int wmain(int argc,wchar_t** argv)try{
    require(argc==2,"Viewer path required");
    App a;
    STARTUPINFOW start{sizeof(STARTUPINFOW)};
    auto args=L"\""+std::wstring(argv[1])+L"\"";
    require(CreateProcessW(argv[1],args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&start,&a.pi)!=0,"Cannot start viewer");
    until([&]{a.discover();return a.main!=nullptr;},"Viewer missing");
    auto menu=GetMenu(a.main);
    require(GetMenuItemCount(menu)==5&&GetMenuItemID(menu,2)==119,"Menu placement");
    a.open(true);
    auto automatic=a.text(ID_BENCH_ISAS);
    require(automatic.starts_with(L"Instructions    ")&&automatic.size()>16,"Auto instructions");
    a.select(ID_BENCH_SIMD,1);
    require(a.text(ID_BENCH_ISAS)==L"Instructions    Scalar","Scalar instructions");
    a.select(ID_BENCH_SIMD,0);
    require(a.text(ID_BENCH_ISAS)==automatic,"Restored instructions");
    require(a.text(ID_BENCH_SUITE).starts_with(L"CPV-2")&&!IsWindowEnabled(a.item(ID_BENCH_JOBS)),"Offline suite");
    a.select(ID_BENCH_SUITE,1);
    a.select(ID_BENCH_MODE,3);
    for(int i=0;i<10;i++)if(i!=5)a.click(ID_BENCH_FIRST+i);
    a.click(ID_BENCH_RUN);
    require(!IsWindowEnabled(a.item(ID_BENCH_SUITE)),"Suite unlocked during CPV-3");
    a.idle();
    require(a.send(ID_BENCH_LIST,LVM_GETITEMCOUNT)==1&&IsWindowEnabled(a.item(ID_BENCH_SAVE)),"CPV-3 HDR");
    a.select(ID_BENCH_SUITE,0);
    require(!a.send(ID_BENCH_LIST,LVM_GETITEMCOUNT)&&!IsWindowEnabled(a.item(ID_BENCH_SAVE)),"Stale results");
    a.select(ID_BENCH_THREADS,2);
    require(IsWindowEnabled(a.item(ID_BENCH_JOBS))&&a.send(ID_BENCH_JOBS,CB_GETCOUNT)==7,"Batch job selector");
    a.select(ID_BENCH_JOBS,1);
    a.select(ID_BENCH_MODE,3);
    for(int i=0;i<10;i++)if(i!=6)a.click(ID_BENCH_FIRST+i);
    a.click(ID_BENCH_PHOTOS);a.click(ID_BENCH_ANIM);
    a.click(ID_BENCH_RUN);a.idle();
    require(a.send(ID_BENCH_LIST,LVM_GETITEMCOUNT)==1&&IsWindowEnabled(a.item(ID_BENCH_SAVE)),"Custom BMP");
    a.select(ID_BENCH_MODE,2);
    require(IsWindowEnabled(a.item(ID_BENCH_MINUTES)),"Stress duration");
    a.select(ID_BENCH_THREADS,1);
    require(!IsWindowEnabled(a.item(ID_BENCH_JOBS)),"Single job selector");
    a.click(ID_BENCH_RUN);a.click(ID_BENCH_STOP);a.idle();
    require(!IsWindowEnabled(a.item(ID_BENCH_COMPARE))&&!IsWindowEnabled(a.item(ID_BENCH_SAVE)),"Cancelled run published a score");
    a.select(ID_BENCH_SUITE,1);
    PostMessageW(a.dialog,WM_CLOSE,0,0);
    until([&]{return !IsWindow(a.dialog);},"Dialog close");
    a.open(false);
    require(a.send(ID_BENCH_SUITE,CB_GETCURSEL)==0,"Reopen must select CPV-2");
    a.click(ID_BENCH_RUN);a.idle(600);
    require(a.send(ID_BENCH_LIST,LVM_GETITEMCOUNT)==28&&IsWindowEnabled(a.item(ID_BENCH_COMPARE)),"Standard did not complete");
    auto overall=a.text(ID_BENCH_OVERALL);
    require(overall.starts_with(L"Overall")&&overall.find_first_of(L"123456789")!=overall.npos,"Missing Overall score");
    std::wcout<<a.text(ID_BENCH_SCORE)<<L" "<<overall<<std::endl;
    a.screenshot(L"benchmark.bmp");
    reports(a);
    a.select(ID_BENCH_MODE,1);
    a.click(ID_BENCH_RUN);
    PostMessageW(a.dialog,WM_CLOSE,0,0);
    until([&]{return !IsWindow(a.dialog);},"Close during extended run");
    std::cout<<"Benchmark menu, F9, Custom, batch jobs, Stress stop, Standard, offline CPV-2, Extended close PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
