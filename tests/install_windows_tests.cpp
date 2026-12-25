#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <objbase.h>
#include <shlobj.h>
#include <sddl.h>
#include <aclapi.h>
#include "install_engine.hpp"
#include "install_wizard_checks.hpp"
#include "install_state.hpp"
#include "install_legacy_fixture.hpp"
#include "format_registry.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>
#ifndef CPV_INSTALL_TESTING
#error This test must use its isolated installer build.
#endif
using namespace cpv::install;
namespace fs=std::filesystem;
namespace {
unsigned checks=0,graceful_closes=0,forced_cleanup_closes=0;std::vector<std::string> cases;
struct UninstallObservation {std::string outcome="not_run",directory,hash;std::uint64_t bytes{};bool process_exited{},retained_fixture_removed{};} uninstall_observation;
void require(bool b,const char* message){++checks;if(!b)throw std::runtime_error(message);}
template<class F>void reject(F&& fn,const char* message){bool rejected=false;try{fn();}catch(const std::exception&){rejected=true;}require(rejected,message);}
void pass(const char* name){cases.emplace_back(name);std::cout<<name<<" PASS\n";}
std::string random_id(){GUID g{};require(SUCCEEDED(CoCreateGuid(&g)),"GUID");constexpr char hex[]="0123456789abcdef";std::string out;for(auto b:std::span(reinterpret_cast<const unsigned char*>(&g),sizeof(g))){out+=hex[b>>4];out+=hex[b&15];}return out;}
std::wstring wide(std::string_view s){return {s.begin(),s.end()};}
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;
    Handle()=default;explicit Handle(HANDLE v):h(v){}
    ~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    Handle(Handle&& other) noexcept:h(std::exchange(other.h,INVALID_HANDLE_VALUE)){}
    Handle& operator=(Handle&& other) noexcept{if(this!=&other){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=std::exchange(other.h,INVALID_HANDLE_VALUE);}return *this;}
};
struct Process {
    Handle process,thread;DWORD pid{},thread_id{},startup_flags{};WORD startup_show{};std::uint64_t created{};
    Process()=default;Process(const Process&)=delete;Process& operator=(const Process&)=delete;
    Process(Process&&)=default;Process& operator=(Process&&)=default;
    ~Process(){if(process.h!=INVALID_HANDLE_VALUE&&WaitForSingleObject(process.h,0)==WAIT_TIMEOUT){TerminateProcess(process.h,99);WaitForSingleObject(process.h,5000);}}
};
void describe_process(const char* label,const Process& process);
Process start(const fs::path& file,const std::wstring& args,bool gui=false,HANDLE output=nullptr){
    STARTUPINFOW s{};s.cb=sizeof(s);if(output){s.dwFlags=STARTF_USESTDHANDLES;s.hStdOutput=output;s.hStdError=output;s.hStdInput=GetStdHandle(STD_INPUT_HANDLE);}
    if(gui){s.dwFlags|=STARTF_USESHOWWINDOW;s.wShowWindow=SW_SHOWMAXIMIZED;}
    auto command=quote_argument(file.native());if(!args.empty())command+=L" "+args;PROCESS_INFORMATION p{};
    require(CreateProcessW(file.c_str(),command.data(),nullptr,nullptr,output?TRUE:FALSE,0,nullptr,file.parent_path().c_str(),&s,&p)!=FALSE,"CreateProcess fixture");
    Process out;out.process=Handle(p.hProcess);out.thread=Handle(p.hThread);out.pid=p.dwProcessId;out.thread_id=p.dwThreadId;out.startup_flags=s.dwFlags;out.startup_show=s.wShowWindow;
    FILETIME created{},exit{},kernel{},user{};require(GetProcessTimes(p.hProcess,&created,&exit,&kernel,&user)!=FALSE,"process creation time");out.created=(std::uint64_t(created.dwHighDateTime)<<32)|created.dwLowDateTime;
    if(gui){require(WaitForInputIdle(p.hProcess,20000)==WAIT_OBJECT_0,"viewer initialized");describe_process("after_input_idle",out);}return out;
}
DWORD wait(Process& p,DWORD ms=30000){require(WaitForSingleObject(p.process.h,ms)==WAIT_OBJECT_0,"child process timeout");DWORD code=0;require(GetExitCodeProcess(p.process.h,&code)!=FALSE,"child exit code");return code;}
std::pair<DWORD,std::string> capture(const fs::path& file,const std::wstring& args){
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};HANDLE reader=INVALID_HANDLE_VALUE,writer=INVALID_HANDLE_VALUE;require(CreatePipe(&reader,&writer,&sa,0)!=FALSE,"capture pipe");Handle read(reader),write(writer);require(SetHandleInformation(read.h,HANDLE_FLAG_INHERIT,0)!=FALSE,"capture inheritance");
    auto child=start(file,args,false,write.h);write=Handle();const auto exit=wait(child,45000);std::string text;char buffer[1024];DWORD got=0;
    while(ReadFile(read.h,buffer,sizeof(buffer),&got,nullptr)&&got){require(text.size()+got<65536,"bounded child report");text.append(buffer,got);}text.erase(std::remove(text.begin(),text.end(),'\r'),text.end());return {exit,text};
}
std::optional<bool> interactive_window_station(){
    USEROBJECTFLAGS flags{};DWORD bytes=0;const auto station=GetProcessWindowStation();
    if(!station||!GetUserObjectInformationW(station,UOI_FLAGS,&flags,sizeof(flags),&bytes)||bytes!=sizeof(flags)||flags.fReserved)return std::nullopt;
    return (flags.dwFlags&WSF_VISIBLE)!=0;
}
bool requested_window_ready(HWND window){
    // Use the same station contract as the production launch check. A missing
    // WS_VISIBLE bit never becomes ready, including on an offscreen station.
    const auto interactive=interactive_window_station();
    return interactive.has_value()&&(GetWindowLongPtrW(window,GWL_STYLE)&WS_VISIBLE)!=0&&(!*interactive||IsWindowVisible(window)!=FALSE);
}
HWND window_for(DWORD pid){
    struct Context{DWORD pid;HWND hwnd{};} context{pid};
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0));if(snapshot.h==INVALID_HANDLE_VALUE)return nullptr;
    THREADENTRY32 entry{};entry.dwSize=sizeof(entry);
    if(Thread32First(snapshot.h,&entry))do{if(entry.th32OwnerProcessID==pid)EnumThreadWindows(entry.th32ThreadID,[](HWND hwnd,LPARAM data)->BOOL{
        auto& c=*reinterpret_cast<Context*>(data);DWORD pid=0;GetWindowThreadProcessId(hwnd,&pid);wchar_t name[64]{};GetClassNameW(hwnd,name,64);
        if(pid==c.pid&&GetWindow(hwnd,GW_OWNER)==nullptr&&std::wstring_view(name)==L"CPVNativeWindow"&&requested_window_ready(hwnd)){c.hwnd=hwnd;return FALSE;}return TRUE;
    },reinterpret_cast<LPARAM>(&context));}while(!context.hwnd&&Thread32Next(snapshot.h,&entry));
    return context.hwnd;
}
std::string diagnostic_text(std::wstring_view value){
    if(value.empty())return {};
    const auto count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);if(count<=0)return "(unprintable)";
    std::string output(static_cast<std::size_t>(count),'\0');WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),output.data(),count,nullptr,nullptr);return output;
}
std::string object_name(HANDLE object){wchar_t name[512]{};DWORD required=0;if(!object||!GetUserObjectInformationW(object,UOI_NAME,name,sizeof(name),&required))return "unavailable:"+std::to_string(GetLastError());return diagnostic_text(name);}
struct WindowDiagnostic {DWORD pid{};unsigned count{};const char* kind{};};
BOOL CALLBACK diagnostic_window(HWND window,LPARAM parameter){
    auto& context=*reinterpret_cast<WindowDiagnostic*>(parameter);DWORD pid=0;const auto tid=GetWindowThreadProcessId(window,&pid);if(pid!=context.pid)return TRUE;++context.count;
    wchar_t name[128]{},title[512]{};GetClassNameW(window,name,128);GetWindowTextW(window,title,512);const auto owner=GetWindow(window,GW_OWNER);DWORD owner_pid=0;if(owner)GetWindowThreadProcessId(owner,&owner_pid);
    const auto style=GetWindowLongPtrW(window,GWL_STYLE),extended=GetWindowLongPtrW(window,GWL_EXSTYLE);RECT rect{};GetWindowRect(window,&rect);
    std::cout<<"WINDOW_DIAG kind="<<context.kind<<" pid="<<pid<<" tid="<<tid<<" hwnd="<<reinterpret_cast<std::uintptr_t>(window)<<" class="<<diagnostic_text(name)<<" title="<<diagnostic_text(title)<<" visible="<<IsWindowVisible(window)<<" own_WS_VISIBLE="<<((style&WS_VISIBLE)!=0)<<" owner="<<reinterpret_cast<std::uintptr_t>(owner)<<" owner_pid="<<owner_pid<<" style="<<static_cast<std::uintptr_t>(style)<<" exstyle="<<static_cast<std::uintptr_t>(extended)<<" rect="<<rect.left<<','<<rect.top<<','<<rect.right<<','<<rect.bottom<<'\n';return TRUE;
}
void describe_process(const char* label,const Process& process){
    DWORD code=0,caller_session=DWORD(-1),child_session=DWORD(-1);GetExitCodeProcess(process.process.h,&code);ProcessIdToSessionId(GetCurrentProcessId(),&caller_session);ProcessIdToSessionId(process.pid,&child_session);
    const auto station=GetProcessWindowStation();const auto desktop=GetDesktopWindow();USEROBJECTFLAGS flags{};DWORD needed=0;SetLastError(ERROR_SUCCESS);const bool flags_ok=GetUserObjectInformationW(station,UOI_FLAGS,&flags,sizeof(flags),&needed)!=FALSE;const auto flag_error=GetLastError();
    const auto desktop_style=GetWindowLongPtrW(desktop,GWL_STYLE);STARTUPINFOW caller{};caller.cb=sizeof(caller);GetStartupInfoW(&caller);
    std::wstring image(32768,L'\0');DWORD image_count=static_cast<DWORD>(image.size());if(QueryFullProcessImageNameW(process.process.h,0,image.data(),&image_count))image.resize(image_count);else image=L"(unavailable)";
    std::cout<<"PROCESS_DIAG label="<<label<<" caller_pid="<<GetCurrentProcessId()<<" caller_tid="<<GetCurrentThreadId()<<" pid="<<process.pid<<" main_tid="<<process.thread_id<<" creation="<<process.created<<" image="<<diagnostic_text(image)<<" exit="<<code<<" idle="<<WaitForInputIdle(process.process.h,0)<<" startup_flags="<<process.startup_flags<<" startup_show="<<process.startup_show<<" caller_startup_flags="<<caller.dwFlags<<" caller_startup_show="<<caller.wShowWindow<<" caller_startup_desktop="<<(caller.lpDesktop?diagnostic_text(caller.lpDesktop):"(null)")<<" caller_session="<<caller_session<<" child_session="<<child_session<<" station="<<object_name(station)<<" station_flags_ok="<<flags_ok<<" station_flags_error="<<flag_error<<" station_flags="<<flags.dwFlags<<" station_WSF_VISIBLE="<<((flags.dwFlags&WSF_VISIBLE)!=0)<<" caller_desktop="<<object_name(GetThreadDesktop(GetCurrentThreadId()))<<" desktop_hwnd="<<reinterpret_cast<std::uintptr_t>(desktop)<<" desktop_visible="<<IsWindowVisible(desktop)<<" desktop_WS_VISIBLE="<<((desktop_style&WS_VISIBLE)!=0)<<" desktop_style="<<static_cast<std::uintptr_t>(desktop_style)<<'\n';
    Handle threads(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0));THREADENTRY32 entry{};entry.dwSize=sizeof(entry);unsigned count=0;
    if(threads.h!=INVALID_HANDLE_VALUE&&Thread32First(threads.h,&entry))do{if(entry.th32OwnerProcessID!=process.pid)continue;++count;const auto thread_desktop=GetThreadDesktop(entry.th32ThreadID);const auto desktop_error=thread_desktop?0:GetLastError();WindowDiagnostic windows{process.pid,0,"thread"};SetLastError(ERROR_SUCCESS);const auto result=EnumThreadWindows(entry.th32ThreadID,diagnostic_window,reinterpret_cast<LPARAM>(&windows));const auto error=GetLastError();
        std::cout<<"THREAD_DIAG pid="<<process.pid<<" tid="<<entry.th32ThreadID<<" desktop="<<object_name(thread_desktop)<<" desktop_error="<<desktop_error<<" windows="<<windows.count<<" enum_result="<<result<<" enum_error="<<error<<'\n';
    }while(Thread32Next(threads.h,&entry));
    WindowDiagnostic global{process.pid,0,"desktop-wide"};SetLastError(ERROR_SUCCESS);const auto enumerated=EnumWindows(diagnostic_window,reinterpret_cast<LPARAM>(&global));const auto enum_error=GetLastError();
    std::cout<<"PROCESS_DIAG_END label="<<label<<" pid="<<process.pid<<" threads="<<count<<" desktop_windows="<<global.count<<" enum_result="<<enumerated<<" enum_error="<<enum_error<<'\n'<<std::flush;
}
bool close_viewer(DWORD pid){
    Handle process(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_TERMINATE,FALSE,pid));if(process.h==nullptr||process.h==INVALID_HANDLE_VALUE)return false;
    auto hwnd=window_for(pid);const bool posted=hwnd&&PostMessageW(hwnd,WM_CLOSE,0,0);
    if(posted&&WaitForSingleObject(process.h,5000)==WAIT_OBJECT_0){++graceful_closes;return true;}
    if(WaitForSingleObject(process.h,0)==WAIT_TIMEOUT){++forced_cleanup_closes;std::cerr<<"Test cleanup used TerminateProcess for owned child pid="<<pid<<", hwnd="<<(hwnd?1:0)<<", WM_CLOSE="<<posted<<'\n';TerminateProcess(process.h,99);WaitForSingleObject(process.h,5000);}return false;
}
std::wstring title_for(DWORD pid){auto window=window_for(pid);std::wstring title(4096,L'\0');auto n=window?GetWindowTextW(window,title.data(),static_cast<int>(title.size())):0;title.resize(static_cast<std::size_t>(n));return title;}
bool photo_reopened(DWORD pid,const fs::path& photo){const auto end=GetTickCount64()+15000;do{if(title_for(pid).find(photo.filename().native())!=std::wstring::npos)return true;Sleep(25);}while(GetTickCount64()<end);return false;}
DWORD find_viewer(const fs::path& path){
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));if(snapshot.h==INVALID_HANDLE_VALUE)return 0;
    PROCESSENTRY32W entry{};entry.dwSize=sizeof(entry);
    if(Process32FirstW(snapshot.h,&entry))do{
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,entry.th32ProcessID));if(!process.h||process.h==INVALID_HANDLE_VALUE||WaitForSingleObject(process.h,0)!=WAIT_TIMEOUT)continue;
        std::wstring image(32768,L'\0');DWORD n=static_cast<DWORD>(image.size());if(!QueryFullProcessImageNameW(process.h,0,image.data(),&n))continue;image.resize(n);
        std::error_code error;if(fs::equivalent(fs::path(image),path,error)&&!error&&window_for(entry.th32ProcessID))return entry.th32ProcessID;
    }while(Process32NextW(snapshot.h,&entry));return 0;
}
void write(const fs::path& path,std::span<const std::uint8_t> bytes){std::ofstream f(path,std::ios::binary|std::ios::trunc);f.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));f.close();require(static_cast<bool>(f),"write test fixture");}
std::uint16_t u16(const std::vector<std::uint8_t>& b,std::size_t p){return static_cast<std::uint16_t>(b.at(p)|unsigned(b.at(p+1))<<8);}
std::uint32_t u32(const std::vector<std::uint8_t>& b,std::size_t p){return std::uint32_t(u16(b,p))|(std::uint32_t(u16(b,p+2))<<16);}
void put16(std::vector<std::uint8_t>& b,std::size_t p,std::uint16_t value){b.at(p)=static_cast<std::uint8_t>(value);b.at(p+1)=static_cast<std::uint8_t>(value>>8);}
void put32(std::vector<std::uint8_t>& b,std::size_t p,std::uint32_t value){put16(b,p,static_cast<std::uint16_t>(value));put16(b,p+2,static_cast<std::uint16_t>(value>>16));}
std::vector<std::uint8_t> older(std::vector<std::uint8_t> bytes,const Version& expected){
    // Independent resource-directory traversal changes only the fixed version
    // of a test copy. The real qualified viewer/setup inputs stay immutable.
    const auto pe=u32(bytes,0x3c),opt=pe+24,sections=opt+u16(bytes,pe+20);const auto count=u16(bytes,pe+6);
    auto offset=[&](std::uint32_t rva){for(unsigned i=0;i<count;++i){const auto p=sections+i*40,va=u32(bytes,p+12),n=u32(bytes,p+16);if(rva>=va&&rva-va<n)return u32(bytes,p+20)+(rva-va);}throw std::runtime_error("test resource mapping");};
    const auto resource=offset(u32(bytes,opt+128));std::uint32_t type=0;
    for(unsigned i=0,n=unsigned(u16(bytes,resource+12))+u16(bytes,resource+14);i<n;++i){auto p=resource+16+i*8;if(u32(bytes,p)==16)type=u32(bytes,p+4)&0x7fffffffu;}
    require(type!=0,"test version type");const auto name=u32(bytes,resource+type+20)&0x7fffffffu;const auto leaf=u32(bytes,resource+name+20);const auto version=offset(u32(bytes,resource+leaf));
    const auto fixed=version+40;require(u32(bytes,fixed)==0xfeef04bd,"test fixed version");
    put32(bytes,fixed+8,(std::uint32_t(expected[0])<<16)|expected[1]);put32(bytes,fixed+12,(std::uint32_t(expected[2])<<16)|expected[3]);put32(bytes,fixed+16,(std::uint32_t(expected[0])<<16)|expected[1]);put32(bytes,fixed+20,(std::uint32_t(expected[2])<<16)|expected[3]);
    require(inspect_pe(bytes).file_version==expected&&inspect_pe(bytes).product_version==expected,"test old version identity");return bytes;
}
std::vector<std::uint8_t> bmp(){std::vector<std::uint8_t> b(78);b[0]='B';b[1]='M';put32(b,2,78);put32(b,10,54);put32(b,14,40);put32(b,18,3);put32(b,22,2);put16(b,26,1);put16(b,28,24);put32(b,34,24);for(std::size_t i=54;i<b.size();++i)b[i]=static_cast<std::uint8_t>(i*37);return b;}
std::optional<RegistryData> query(const std::wstring& key,const wchar_t* name){
    HKEY h=nullptr;auto code=RegOpenKeyExW(HKEY_CURRENT_USER,key.c_str(),0,KEY_QUERY_VALUE|KEY_WOW64_64KEY,&h);if(code==ERROR_FILE_NOT_FOUND||code==ERROR_PATH_NOT_FOUND)return std::nullopt;require(code==ERROR_SUCCESS,"query test registration");
    RegistryData value;DWORD type=0,size=0;code=RegQueryValueExW(h,name,nullptr,&type,nullptr,&size);if(code==ERROR_FILE_NOT_FOUND){RegCloseKey(h);return std::nullopt;}require(code==ERROR_SUCCESS&&size<=(std::wstring_view(name)==L"InstallState"?state_limit/4:65536),"registration size");value.bytes.resize(size);code=RegQueryValueExW(h,name,nullptr,&type,value.bytes.data(),&size);RegCloseKey(h);require(code==ERROR_SUCCESS,"registration value");value.type=static_cast<std::uint32_t>(type);return value;
}
RegistryData str(std::wstring_view value){RegistryData out{REG_SZ,{}};out.bytes.resize((value.size()+1)*2);for(std::size_t i=0;i<value.size();++i){out.bytes[i*2]=static_cast<std::uint8_t>(value[i]);out.bytes[i*2+1]=static_cast<std::uint8_t>(static_cast<unsigned>(value[i])>>8);}return out;}
void set(const std::wstring& key,const wchar_t* name,const RegistryData& value){HKEY h=nullptr;DWORD disposition=0;require(RegCreateKeyExW(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_SET_VALUE|KEY_WOW64_64KEY,nullptr,&h,&disposition)==ERROR_SUCCESS,"create test registration");auto result=RegSetValueExW(h,name,0,value.type,value.bytes.data(),static_cast<DWORD>(value.bytes.size()));RegCloseKey(h);require(result==ERROR_SUCCESS,"set test registration");}
struct Sandbox {
    std::string id=random_id();fs::path root=fs::temp_directory_path()/(L"CPV-Install-Test-"+wide(id));Environment env=Environment::isolated(root,wide(id));
    ~Sandbox(){for(auto name:{viewer_filename,std::wstring_view(L"portable.exe")}){auto pid=find_viewer(root/fs::path(name));if(pid)close_viewer(pid);}std::error_code ec;fs::remove_all(root,ec);RegDeleteTreeW(HKEY_CURRENT_USER,env.registry_prefix().c_str());RegDeleteKeyW(HKEY_CURRENT_USER,env.registry_prefix().c_str());}
    std::wstring key(std::wstring_view relative)const{return env.registry_prefix()+L"\\"+std::wstring(relative);}
};
struct Events {
    std::wstring ready_name=std::wstring(ready_event_prefix)+wide(random_id()),proceed_name=std::wstring(ready_event_prefix)+wide(random_id());
    Handle ready{CreateEventW(nullptr,TRUE,FALSE,ready_name.c_str())},proceed{CreateEventW(nullptr,TRUE,FALSE,proceed_name.c_str())};
    Events(){require(ready.h&&proceed.h,"update events");}
};
// A delete-pending NTFS path can briefly return ACCESS_DENIED. It is
// still pending until Windows explicitly reports the file or path missing.
bool staging_pending(const fs::path& path){
    if(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES)return true;
    const auto error=GetLastError();
    return error!=ERROR_FILE_NOT_FOUND&&error!=ERROR_PATH_NOT_FOUND;
}
struct Staging {
    std::string id=random_id();fs::path directory,path,marker;
    Staging(std::span<const std::uint8_t> setup,std::string_view hash){
        PWSTR local=nullptr;require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))&&local,"private staging parent");directory=fs::path(local)/(std::wstring(update_staging_prefix)+wide(id));CoTaskMemFree(local);
        Handle token;HANDLE raw=nullptr;require(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw)!=FALSE,"private staging token");token=Handle(raw);DWORD size=0;GetTokenInformation(token.h,TokenUser,nullptr,0,&size);std::vector<std::uint8_t> info(size);require(GetTokenInformation(token.h,TokenUser,info.data(),size,&size)!=FALSE,"private staging SID");LPWSTR sid=nullptr;require(ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(info.data())->User.Sid,&sid)!=FALSE,"private staging SID text");
        const auto sddl=L"O:"+std::wstring(sid)+L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;"+std::wstring(sid)+L")";LocalFree(sid);PSECURITY_DESCRIPTOR descriptor=nullptr;require(ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&descriptor,nullptr)!=FALSE,"private staging descriptor");SECURITY_ATTRIBUTES security{sizeof(security),descriptor,FALSE};const auto made=CreateDirectoryW(directory.c_str(),&security);LocalFree(descriptor);require(made!=FALSE,"private staging create");
        path=directory/fs::path(setup_filename);marker=directory/fs::path(update_staging_marker);write(path,setup);const auto text=staging_marker(id,hash);write(marker,{reinterpret_cast<const std::uint8_t*>(text.data()),text.size()});
    }
    ~Staging(){DeleteFileW(path.c_str());DeleteFileW(marker.c_str());RemoveDirectoryW(directory.c_str());}
};
struct CleanupLog {
    fs::path path;Handle output;
    explicit CleanupLog(const wchar_t* name=L"staging-cleanup.txt"){
        const auto directory=fs::current_path()/L"install-qualification";fs::create_directories(directory);path=directory/name;
        SECURITY_ATTRIBUTES security{sizeof(security),nullptr,TRUE};
        output=Handle(CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&security,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));require(output.h!=INVALID_HANDLE_VALUE,"create bounded cleanup diagnostics");
    }
    std::string finish(){output=Handle();const auto bytes=read_regular_file(path,65536);std::cout.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));std::cout<<std::flush;return {bytes.begin(),bytes.end()};}
};
void describe_cleanup_path(const char* role,const fs::path& path){
    SetLastError(ERROR_SUCCESS);const auto attributes=GetFileAttributesW(path.c_str());const auto error=attributes==INVALID_FILE_ATTRIBUTES?GetLastError():ERROR_SUCCESS;
    std::cout<<"CLEANUP_PATH role="<<role<<" path="<<diagnostic_text(path.native())<<" attributes="<<attributes<<" query_error="<<error;
    if(attributes!=INVALID_FILE_ATTRIBUTES){
        Handle file(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        BY_HANDLE_FILE_INFORMATION info{};const bool queried=file.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(file.h,&info)!=FALSE;const auto query_error=queried?ERROR_SUCCESS:GetLastError();
        std::cout<<" identity_ok="<<queried<<" identity_error="<<query_error<<" volume="<<info.dwVolumeSerialNumber<<" file_id="<<((std::uint64_t(info.nFileIndexHigh)<<32)|info.nFileIndexLow)<<" links="<<info.nNumberOfLinks<<" bytes="<<((std::uint64_t(info.nFileSizeHigh)<<32)|info.nFileSizeLow);
    }
    std::cout<<'\n'<<std::flush;
}
std::set<fs::path> uninstall_directories(){
    PWSTR local=nullptr;require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))&&local,"temporary uninstall parent");const auto root=fs::path(local)/L"Temp";CoTaskMemFree(local);
    std::set<fs::path> result;for(const auto& entry:fs::directory_iterator(root))if(entry.path().filename().native().starts_with(L"CPV-Uninstall-"))result.insert(entry.path());return result;
}
fs::path wait_uninstall_worker(const std::string& log){
    std::istringstream input(log);std::string line,nonce;std::uint64_t pid=0,created=0;unsigned found=0;
    while(std::getline(input,line))if(line.starts_with("UNINSTALL_WORKER ")){
        std::istringstream values(line.substr(17));std::string extra;require(bool(values>>pid>>created>>nonce)&&!(values>>extra),"exact temporary-worker process record");++found;
    }
    require(found==1&&pid>0&&pid<=DWORD(-1)&&created>0&&valid_nonce(nonce),"bound temporary-worker PID, creation time and nonce");
    PWSTR local=nullptr;require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))&&local,"temporary-worker fixed parent");const auto directory=fs::path(local)/L"Temp"/(L"CPV-Uninstall-"+wide(nonce));CoTaskMemFree(local);
    Handle process(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,static_cast<DWORD>(pid)));
    if(!process.h||process.h==INVALID_HANDLE_VALUE){require(GetLastError()==ERROR_INVALID_PARAMETER,"temporary worker is exited, not inaccessible");uninstall_observation.process_exited=true;return directory;}
    FILETIME made{},ended{},kernel{},user{};require(GetProcessTimes(process.h,&made,&ended,&kernel,&user)!=FALSE,"temporary-worker process times");const auto actual=(std::uint64_t(made.dwHighDateTime)<<32)|made.dwLowDateTime;
    if(actual!=created){uninstall_observation.process_exited=true;return directory;} // A reused PID proves the original worker has exited.
    auto exited=[&]{if(WaitForSingleObject(process.h,0)!=WAIT_OBJECT_0)return false;DWORD code=STILL_ACTIVE;require(GetExitCodeProcess(process.h,&code)!=FALSE&&code==0,"observed worker exits normally");uninstall_observation.process_exited=true;return true;};
    if(exited())return directory;
    std::wstring image(32768,L'\0');DWORD count=static_cast<DWORD>(image.size());const auto queried=QueryFullProcessImageNameW(process.h,0,image.data(),&count);
    if(!queried&&exited())return directory;
    require(queried!=FALSE,"bound worker executable path");image.resize(count);
    const auto expected=directory/fs::path(setup_filename);std::error_code error;const bool equivalent=fs::equivalent(fs::path(image),expected,error);
    require((equivalent&&!error)||CompareStringOrdinal(image.c_str(),static_cast<int>(image.size()),expected.c_str(),static_cast<int>(expected.native().size()),TRUE)==CSTR_EQUAL,"bound worker uses the exact temporary copy");
    require(WaitForSingleObject(process.h,45000)==WAIT_OBJECT_0,"temporary worker exits within its bound");DWORD exit=STILL_ACTIVE;require(GetExitCodeProcess(process.h,&exit)!=FALSE&&exit==0,"observed worker exits normally");uninstall_observation.process_exited=true;return directory;
}
std::wstring update_command(const Request& r){
    std::vector<std::wstring> args={L"--apply-update",L"--quiet",L"--target",r.target,L"--parent-pid",std::to_wstring(r.parent_pid),L"--parent-created",std::to_wstring(r.parent_created),L"--expected-sha256",wide(r.expected_sha256),L"--ready-event",r.ready_event,L"--proceed-event",r.proceed_event,L"--setup-sha256",wide(r.setup_sha256),L"--staging-token",wide(r.staging_token)};
    if(!r.reopen.empty()){args.emplace_back(L"--reopen");args.push_back(r.reopen);}parse_arguments(args);std::wstring command;for(const auto& argument:args){if(!command.empty())command+=L' ';command+=quote_argument(argument);}return command;
}
Request update_request(const fs::path& target,const Process& parent,const Events& events,const fs::path& photo={}){
    Request r;r.action=Action::apply_update;r.quiet=true;r.target=target.native();r.parent_pid=parent.pid;r.parent_created=parent.created;r.expected_sha256=sha256(read_regular_file(target));r.ready_event=events.ready_name;r.proceed_event=events.proceed_name;r.reopen=photo.native();return r;
}
void make_junction(const fs::path& link,const fs::path& destination){
    require(CreateDirectoryW(link.c_str(),nullptr)!=FALSE,"junction directory");const auto substitute=L"\\??\\"+destination.native(),print=destination.native();
    std::vector<std::uint8_t> b(16+(substitute.size()+1+print.size()+1)*2);put32(b,0,IO_REPARSE_TAG_MOUNT_POINT);put16(b,4,static_cast<std::uint16_t>(b.size()-8));put16(b,8,0);put16(b,10,static_cast<std::uint16_t>(substitute.size()*2));put16(b,12,static_cast<std::uint16_t>((substitute.size()+1)*2));put16(b,14,static_cast<std::uint16_t>(print.size()*2));
    for(std::size_t i=0;i<substitute.size();++i)put16(b,16+i*2,static_cast<std::uint16_t>(substitute[i]));for(std::size_t i=0;i<print.size();++i)put16(b,16+(substitute.size()+1+i)*2,static_cast<std::uint16_t>(print[i]));
    Handle file(CreateFileW(link.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));require(file.h!=INVALID_HANDLE_VALUE,"junction handle");DWORD returned=0;require(DeviceIoControl(file.h,FSCTL_SET_REPARSE_POINT,b.data(),static_cast<DWORD>(b.size()),nullptr,0,&returned,nullptr)!=FALSE,"create junction");
}
std::vector<std::uint8_t> snapshot(const fs::path& root){return read_regular_file(root/fs::path(state_filename),state_limit);}
void owned_unchanged(const Sandbox& sandbox,const std::vector<std::uint8_t>& bytes){
    require(snapshot(sandbox.root)==bytes,"complete ownership manifest restored");const auto state=decode_state(bytes);
    for(const auto& file:state.files)require(sha256(read_regular_file(sandbox.root/file.name))==file.hash,"every prior owned file restored");
    for(const auto& value:state.registry)require(query(sandbox.key(value.key),value.name.c_str())==value.data,"every prior owned registration value restored");
    require(!fs::exists(sandbox.root/L"install-transaction.cpv"),"rollback journal cleaned only after restoration");
}
struct Module {HMODULE value{};~Module(){if(value)FreeLibrary(value);}void release(){require(value&&FreeLibrary(value),"release only test-owned module mapping");value=nullptr;}};
void report(const Package& current,const Package& previous,bool published_previous){
    const auto interactive=interactive_window_station();require(interactive.has_value(),"successful window-station identity query for qualification report");
    const auto directory=fs::current_path()/L"install-qualification";fs::create_directories(directory);std::ofstream out(directory/L"report.json",std::ios::binary);
    out<<"{\"status\":\"PASS\",\"scope\":\"isolated_windows_installer\",\"checks\":"<<checks<<",\"graceful_close_count\":"<<graceful_closes<<",\"forced_cleanup_close_count\":"<<forced_cleanup_closes<<",\"version\":\""<<version_string(current.viewer.version)<<"\",\"viewer_sha256\":\""<<current.viewer.expected_sha256<<"\",\"viewer_bytes\":"<<current.viewer.bytes.size()<<",\"setup_sha256\":\""<<sha256(current.setup)<<"\",\"setup_bytes\":"<<current.setup.size();
    if(current.thumbnail)out<<",\"thumbnail_sha256\":\""<<current.thumbnail->expected_sha256<<"\",\"thumbnail_bytes\":"<<current.thumbnail->bytes.size();
    out<<",\"previous_release_assets\":"<<(published_previous?"true":"false")<<",\"previous_version\":\""<<version_string(previous.viewer.version)<<"\",\"previous_viewer_sha256\":\""<<previous.viewer.expected_sha256<<"\",\"previous_viewer_bytes\":"<<previous.viewer.bytes.size()<<",\"previous_setup_sha256\":\""<<sha256(previous.setup)<<"\",\"previous_setup_bytes\":"<<previous.setup.size()<<",\"upgrade_source\":\""<<(published_previous?"published_0.0.5.1_assets":"numeric_version_test_copies")<<"\",\"cases\":[";
    for(std::size_t i=0;i<cases.size();++i){if(i)out<<',';out<<'\"'<<cases[i]<<'\"';}out<<"],\"window_station_interactive\":"<<(*interactive?"true":"false")<<",\"readiness_policy\":\"Own WS_VISIBLE is required; interactive stations also require IsWindowVisible; station query failure rejects readiness\",\"uninstall_temporary_worker\":{\"outcome\":\""<<uninstall_observation.outcome<<"\",\"directory\":\""<<uninstall_observation.directory<<"\",\"sha256\":\""<<uninstall_observation.hash<<"\",\"bytes\":"<<uninstall_observation.bytes<<",\"process_exited\":"<<(uninstall_observation.process_exited?"true":"false")<<",\"retained_fixture_removed\":"<<(uninstall_observation.retained_fixture_removed?"true":"false")<<"}}\n";out.close();require(static_cast<bool>(out),"write qualification report");
}
}
int wmain(int argc,wchar_t** argv){try{
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    if(argc==2&&std::wstring_view(argv[1])==L"--hold-installed-provider"){
        wchar_t host[64]{};
        require(GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",host,64)&&std::wstring_view(host)==L"github-hosted"&&elevated(),"disposable hosted VM required");
        const auto path=Environment::machine().directory()/thumbnail_filename;
        const auto reference=executable_path().parent_path()/thumbnail_filename;
        require(read_regular_file(path)==read_regular_file(reference),"test host must use the built DLL");
        Module mapping{LoadLibraryW(path.c_str())};
        require(mapping.value&&GetProcAddress(mapping.value,"DllGetClassObject"),"host opens provider");
        const auto ready=reference.parent_path()/L"provider-ready";
        write(ready,std::array<std::uint8_t,1>{1});
        const auto end=GetTickCount64()+60000;
        while(fs::exists(path)&&GetTickCount64()<end)Sleep(50);
        require(!fs::exists(path),"provider still at original location");
        Sleep(3500);
        require(GetProcAddress(mapping.value,"DllGetClassObject")!=nullptr,"mapping valid through removal");
        return 0;
    }
    if(argc==4&&std::wstring_view(argv[1])==L"--installed-migration"){
        wchar_t host[64]{};
        require(GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",host,64)&&std::wstring_view(host)==L"github-hosted"&&elevated(),"disposable hosted VM required");
        const auto legacy=Environment::legacy_user(),machine=Environment::machine();
        require(has_installation(legacy)&&!has_installation(machine),"migration requires P6 only");
        const auto old=legacy.directory()/viewer_filename,target=machine.directory()/viewer_filename;
        const auto setup=read_regular_file(fs::absolute(argv[2]));const auto hash=sha256(setup);
        const auto viewer=read_regular_file(fs::absolute(argv[3]));
        Sandbox s;fs::create_directories(s.root);const auto photo=s.root/L"migration photo.bmp";write(photo,bmp());
        auto parent=start(old,quote_argument(photo.native()),true);Events events;Staging staging(setup,hash);
        auto request=update_request(old,parent,events,photo);request.setup_sha256=hash;request.staging_token=staging.id;
        auto updater=start(staging.path,update_command(request),false);
        HANDLE waits[]{events.ready.h,updater.process.h};
        require(WaitForMultipleObjects(2,waits,FALSE,30000)==WAIT_OBJECT_0,"machine transaction prepared before shutdown");
        // Inspect the distinct, short-lived relay while both sides are
        // waiting. Only the public Setup payload is exposed to approval.
        int relays=0;
        for(const auto& entry:fs::directory_iterator(staging.directory.parent_path())){
            if(!entry.path().filename().native().starts_with(L"CPV-Setup-"))continue;
            ++relays;
            const auto copy=entry.path()/setup_filename;
            require(read_regular_file(copy)==setup,"relay bytes match the private Setup");
            PACL acl=nullptr;PSECURITY_DESCRIPTOR sd=nullptr;
            require(GetNamedSecurityInfoW(const_cast<LPWSTR>(copy.c_str()),SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,
                nullptr,nullptr,&acl,nullptr,&sd)==ERROR_SUCCESS&&acl,"relay ACL");
            bool admin_read=false;
            for(DWORD i=0;i<acl->AceCount;++i){
                void* raw=nullptr;
                require(GetAce(acl,i,&raw)!=FALSE,"read relay access rule");
                const auto rule=static_cast<ACCESS_ALLOWED_ACE*>(raw);
                if(rule->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE||!IsWellKnownSid(&rule->SidStart,WinBuiltinAdministratorsSid))continue;
                constexpr DWORD access=FILE_READ_DATA|FILE_EXECUTE;
                if((rule->Mask&access)==access)admin_read=true;
            }
            LocalFree(sd);
            require(admin_read,"approving administrator can read and execute the verified worker");
        }
        require(relays==1,"exactly one installation worker image");
        Handle reader(CreateFileW(staging.path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        require(reader.h!=INVALID_HANDLE_VALUE,"hold temporary setup reader during migration");
        require(SetEvent(events.proceed.h)&&close_viewer(parent.pid),"close P6 after approval");
        require(wait(updater,90000)==0,"machine update exit");
        Sleep(150);
        reader=Handle();

        const auto pid=find_viewer(target);
        require(pid&&photo_reopened(pid,photo)&&read_regular_file(target)==viewer,"machine viewer reopens same photo");
        const auto deadline=GetTickCount64()+15000;
        while(staging_pending(staging.directory)&&GetTickCount64()<deadline)Sleep(25);
        if(fs::exists(staging.directory)){
            for(const auto& item:fs::directory_iterator(staging.directory))
                std::wcerr<<L"Unexpected staging entry: "<<item.path().filename()<<L'\n';
        }
        require(!fs::exists(staging.directory),"private update staging survived Setup exit");
        require(!fs::exists(old),"legacy viewer survived successful migration");
        require(close_viewer(pid),"close migrated viewer");
        std::cout<<"Installed P6 to P8 machine Reload and photo reopening PASS\n";return 0;
    }
    if(argc==5&&std::wstring_view(argv[1])==L"--crash"){
        const auto viewer=read_regular_file(fs::absolute(argv[2])),setup=read_regular_file(fs::absolute(argv[3]));const auto version=inspect_pe(viewer).file_version;const auto hash=sha256(viewer);
        auto env=Environment::isolated(fs::temp_directory_path()/(L"CPV-Install-Test-"+std::wstring(argv[4])),argv[4]);env.inject([](Checkpoint p){if(p==Checkpoint::first_file)TerminateProcess(GetCurrentProcess(),86);});Request r;r.action=Action::install;r.quiet=true;execute(env,{{viewer,hash,version,viewer_filename},setup},r);return 87;
    }
    require(argc==4||argc==5||argc==7,"Usage: install_windows_tests VIEWER SETUP ISOLATED_SETUP_FIXTURE [THUMBNAIL_DLL [P6_VIEWER P6_SETUP]]");
    wizard_test::run();std::cout<<"Setup two-page wizard, aligned file types, DPI, navigation, bulk selection and cancellation PASS\n";
    const auto viewer_path=fs::absolute(argv[1]),setup_path=fs::absolute(argv[2]),fixture_path=fs::absolute(argv[3]);
    const auto viewer=read_regular_file(viewer_path),setup=read_regular_file(setup_path);const auto version=inspect_pe(viewer).file_version;const auto viewer_hash=sha256(viewer),setup_hash=sha256(setup);
    Package package{{viewer,viewer_hash,version,viewer_filename},setup};Request install;install.action=Action::install;install.quiet=true;Request refresh=install;Request uninstall=install;uninstall.action=Action::uninstall;
    std::vector<std::uint8_t> thumbnail;std::string thumbnail_hash;fs::path thumbnail_path;Package complete=package;
    if(argc>=5){thumbnail_path=fs::absolute(argv[4]);thumbnail=read_regular_file(thumbnail_path);thumbnail_hash=sha256(thumbnail);complete.thumbnail=Payload{thumbnail,thumbnail_hash,version,thumbnail_filename};validate_payload(*complete.thumbnail);}
    const auto remover=read_regular_file(setup_path.parent_path()/uninstall_filename);
    const auto removal_hash=sha256(remover);
    validate_payload({remover,removal_hash,version,uninstall_filename});
    auto verified=capture(setup_path,L"--verify-package --quiet");
    const auto expected="{\"version\":\""+version_string(version)+"\",\"viewer_sha256\":\""+viewer_hash+"\",\"viewer_bytes\":"+std::to_string(viewer.size())+",\"setup_sha256\":\""+setup_hash+"\",\"setup_bytes\":"+std::to_string(setup.size())+",\"uninstall_sha256\":\""+removal_hash+"\",\"uninstall_bytes\":"+std::to_string(remover.size())+(complete.thumbnail?",\"thumbnail_sha256\":\""+thumbnail_hash+"\",\"thumbnail_bytes\":"+std::to_string(thumbnail.size()):std::string{})+"}\n";
    require(verified.first==0&&verified.second==expected,"production setup embeds exact qualified viewer");
    require(capture(setup_path,L"--install --quiet --fixture-nonce 0123456789abcdef0123456789abcdef").first==2,"production has no test-mode argument");pass("production_package_identity_and_test_mode_rejection");
    for(auto argument:std::vector<std::wstring>{L"",L"a b",L"C:\\folder\\",L"a\\\"b",L"\\\\server\\share\\\u0424\u043e\u0442\u043e \u4e00.png"}){
        const auto command=L"program.exe "+quote_argument(argument);int n=0;auto parsed=CommandLineToArgvW(command.c_str(),&n);require(parsed&&n==2&&parsed[1]==argument,"native Windows command line round trip");LocalFree(parsed);
    }pass("native_argument_quoting");
    {
        Sandbox s;fs::create_directories(s.root);const std::vector<std::uint8_t> note{1,9,8,7};write(s.root/L"user-note.txt",note);
        const auto foreign=str(L"OtherApp.Image"),choice=str(L"unchanged-user-choice");set(s.key(L"Software\\Classes\\.png"),L"",foreign);set(s.key(L"Software\\Classes\\.png\\OpenWithProgids"),L"OtherApp.Image",{REG_NONE,{}});set(s.key(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\.png\\UserChoice"),L"Hash",choice);set(s.key(L"Software\\Classes\\.png\\shellex\\{E357FCCD-A995-4576-B01F-234630154E96}"),L"",str(L"OtherThumbnail"));
        const auto result=execute(s.env,package,install);require(result.installed&&sha256(read_regular_file(s.root/fs::path(viewer_filename)))==viewer_hash&&sha256(read_regular_file(s.root/fs::path(setup_filename)))==setup_hash,"clean installation exact bytes");
        std::wstring short_path(32768,L'\0');const auto short_length=GetShortPathNameW((s.root/fs::path(viewer_filename)).c_str(),short_path.data(),static_cast<DWORD>(short_path.size()));require(short_length&&short_length<short_path.size(),"existing DOS short/long path conversion");short_path.resize(short_length);require(sha256(read_regular_file(fs::path(short_path)))==viewer_hash,"short and long names identify the same verified plain file");
        for(const auto& format:cpv::registered_formats){const auto key=L"Software\\Classes\\"+std::wstring(format.extension)+L"\\OpenWithProgids";require(query(s.key(key),L"ClassicPhotoViewer.Image")==RegistryData{REG_NONE,{}},"OpenWith exact qualified extension");require(query(s.key(L"Software\\matedwq\\ClassicPhotoViewer\\Capabilities\\FileAssociations"),std::wstring(format.extension).c_str())==str(L"ClassicPhotoViewer.Image"),"capability exact extension");}
        require(query(s.key(L"Software\\Classes\\.png"),L"")==foreign&&query(s.key(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\.png\\UserChoice"),L"Hash")==choice,"default association left untouched");
        require(query(s.key(L"Software\\Classes\\.png\\shellex\\{E357FCCD-A995-4576-B01F-234630154E96}"),L"")==str(L"OtherThumbnail"),"P6 leaves existing thumbnail handler");
        require(query(s.key(L"Software\\Classes\\ClassicPhotoViewer.Image\\shell\\open\\command"),L"")==str(quote_argument((s.root/fs::path(viewer_filename)).native())+L" \"%1\""),"quoted OpenWith command");pass("clean_install_capabilities_openwith_userchoice_preservation");
        const auto state=snapshot(s.root);require(DeleteFileW((s.root/fs::path(viewer_filename)).c_str())!=FALSE,"remove missing-file repair fixture");execute(s.env,package,refresh);require(sha256(read_regular_file(s.root/fs::path(viewer_filename)))==viewer_hash,"repair restores missing owned file");
        auto changed=viewer;changed.push_back(71);write(s.root/fs::path(viewer_filename),changed);reject([&]{execute(s.env,package,refresh);},"repair overwrote modified file");require(read_regular_file(s.root/fs::path(viewer_filename))==changed&&snapshot(s.root)==state,"modified file and state preserved");write(s.root/fs::path(viewer_filename),viewer);pass("repair_missing_and_preserve_changed_file");
        set(s.key(L"Software\\matedwq\\ClassicPhotoViewer\\Capabilities"),L"ApplicationDescription",str(L"Changed by another program"));const auto removed=execute(s.env,package,uninstall);
        require(!removed.installed&&!removed.preserved.empty()&&!fs::exists(s.root/fs::path(viewer_filename))&&!fs::exists(s.root/fs::path(setup_filename))&&!fs::exists(s.root/fs::path(state_filename)),"uninstall removes exact owned files");
        require(read_regular_file(s.root/L"user-note.txt")==note&&query(s.key(L"Software\\Classes\\.png"),L"")==foreign&&query(s.key(L"Software\\Classes\\.png\\OpenWithProgids"),L"OtherApp.Image")==RegistryData{REG_NONE,{}}&&query(s.key(L"Software\\matedwq\\ClassicPhotoViewer\\Capabilities"),L"ApplicationDescription")==str(L"Changed by another program"),"uninstall preserves unrelated values and files");pass("ownership_aware_uninstall");
    }
    require(version>Version{0,0,5,4},"upgrade version boundary");
    auto old_version=version;
    fs::path previous_viewer_path,previous_setup_path;std::vector<std::uint8_t> old_viewer,old_setup;
    if(argc==7){
        // The published per-user migration sample stays on P6, even after
        // the all-users P7 build. P7 itself is covered by machine_install.
        old_version=Version{0,0,5,1};
        require(version==Version{0,7,7,0},"published P6-to-professional version boundary");
        previous_viewer_path=fs::absolute(argv[5]);previous_setup_path=fs::absolute(argv[6]);old_viewer=read_regular_file(previous_viewer_path);old_setup=read_regular_file(previous_setup_path);
    }else{
        old_version=Version{0,0,5,4};
        old_viewer=older(viewer,old_version);old_setup=older(setup,old_version);
    }
    const auto old_hash=sha256(old_viewer),old_setup_hash=sha256(old_setup);Package old{{old_viewer,old_hash,old_version,viewer_filename},old_setup};validate_payload(old.viewer);
    if(argc==7){
        const auto prior=inspect_pe(old_setup);require(prior.file_version==old_version&&prior.product_version==old_version&&!prior.is_dll&&prior.subsystem==2&&prior.original_filename==setup_filename&&prior.product_name==L"Classic Photo Viewer UI"&&prior.company_name==L"matedwq","published P6 setup identity");
        const auto proof=capture(previous_setup_path,L"--verify-package --quiet");const auto prior_expected="{\"version\":\"0.0.5.1\",\"viewer_sha256\":\""+old_hash+"\",\"viewer_bytes\":"+std::to_string(old_viewer.size())+",\"setup_sha256\":\""+old_setup_hash+"\",\"setup_bytes\":"+std::to_string(old_setup.size())+"}\n";
        require(proof.first==0&&proof.second==prior_expected,"published P6 setup embeds the actual supplied old viewer; verification only");pass("published_p6_payload_and_package_identity");
    }
    {
        Sandbox s;auto no_association=install;no_association.associations=false;execute(s.env,old,no_association);auto before=snapshot(s.root);
        for(const auto point:{Checkpoint::first_file,Checkpoint::registry_write,Checkpoint::before_state}){
            unsigned writes=0;s.env.inject([&](Checkpoint reached){if(reached==point&&(point!=Checkpoint::registry_write||++writes==5))throw std::runtime_error("injected partial transaction failure");});reject([&]{execute(s.env,package,install);},"injected transaction should fail");s.env.inject({});
            require(sha256(read_regular_file(s.root/fs::path(viewer_filename)))==old_hash&&read_regular_file(s.root/fs::path(setup_filename))==old_setup&&snapshot(s.root)==before&&!fs::exists(s.root/L"install-transaction.cpv"),"complete file/state rollback");
            require(query(s.key(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\ClassicPhotoViewer"),L"DisplayVersion")==str(wide(version_string(old_version))),"registry version rolled back");
        }pass("rollback_partial_files_registration_and_state");
        {
            Handle locked(CreateFileW((s.root/fs::path(viewer_filename)).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));require(locked.h!=INVALID_HANDLE_VALUE,"locked fixture");reject([&]{execute(s.env,package,install);},"locked executable upgrade must fail");require(snapshot(s.root)==before&&sha256(read_regular_file(s.root/fs::path(viewer_filename)))==old_hash,"locked replacement rollback");
        }pass("locked_file_rollback");
        auto crashed=start(executable_path(),L"--crash "+quote_argument(viewer_path.native())+L" "+quote_argument(setup_path.native())+L" "+wide(s.id));require(wait(crashed)==86&&fs::exists(s.root/L"install-transaction.cpv"),"durable interrupted transaction fixture");
        s.env.inject([](Checkpoint point){if(point==Checkpoint::staged)throw std::runtime_error("stop after recovery before new mutation");});reject([&]{execute(s.env,package,refresh);},"stop after crash recovery");s.env.inject({});require(snapshot(s.root)==before&&sha256(read_regular_file(s.root/fs::path(viewer_filename)))==old_hash&&!fs::exists(s.root/L"install-transaction.cpv"),"recovery restores pre-crash bytes and registration");pass("durable_crash_recovery");
        execute(s.env,package,install);const auto upgraded=decode_state(snapshot(s.root));require(upgraded.version==version&&!upgraded.associations&&upgraded.owner==decode_state(before).owner&&sha256(read_regular_file(s.root/fs::path(viewer_filename)))==viewer_hash&&!query(s.key(L"Software\\RegisteredApplications"),L"Classic Photo Viewer"),"upgrade preserves registration opt-out and ownership");
        reject([&]{execute(s.env,old,install);},"downgrade accepted");require(sha256(read_regular_file(s.root/fs::path(viewer_filename)))==viewer_hash,"downgrade leaves current file");pass("upgrade_preserves_options_and_rejects_downgrade");
    }
    {
        Sandbox s;fs::create_directories(s.root);write(s.root/fs::path(viewer_filename),viewer);reject([&]{execute(s.env,package,install);},"fresh install claimed unrelated viewer");require(sha256(read_regular_file(s.root/fs::path(viewer_filename)))==viewer_hash&&!fs::exists(s.root/fs::path(state_filename)),"unowned file preserved");pass("unowned_collision_rejected");
    }
    {
        Sandbox s;execute(s.env,package,install);write(s.root/L"outside.exe",viewer);require(DeleteFileW((s.root/fs::path(viewer_filename)).c_str())!=FALSE&&CreateHardLinkW((s.root/fs::path(viewer_filename)).c_str(),(s.root/L"outside.exe").c_str(),nullptr)!=FALSE,"hardlink fixture");reject([&]{execute(s.env,package,refresh);},"hardlinked owned target accepted");require(fs::file_size(s.root/L"outside.exe")==viewer.size(),"hardlink referent preserved");DeleteFileW((s.root/fs::path(viewer_filename)).c_str());pass("hardlink_target_rejected");
    }
    {
        Sandbox s,outside;fs::create_directories(outside.root);write(outside.root/L"sentinel.bin",std::vector<std::uint8_t>{1,2,3});make_junction(s.root,outside.root);reject([&]{execute(s.env,package,install);},"junction installation path accepted");require(read_regular_file(outside.root/L"sentinel.bin")==std::vector<std::uint8_t>{1,2,3}&&!fs::exists(outside.root/fs::path(viewer_filename)),"junction referent preserved");require(RemoveDirectoryW(s.root.c_str())!=FALSE,"remove only junction link");pass("reparse_directory_rejected");
    }
    {
        Sandbox s;fs::create_directories(s.root);const auto identical=s.root/L"unmodified-copy.exe",patched=s.root/L"previous-source-copy.exe",photo=s.root/L"visibility comparison.bmp";write(identical,viewer);write(patched,old_viewer);write(photo,bmp());
        const auto original_identity=inspect_pe(viewer),patched_identity=inspect_pe(old_viewer);std::size_t differences=0;for(std::size_t i=0;i<viewer.size()&&i<old_viewer.size();++i)differences+=viewer[i]!=old_viewer[i];
        std::cout<<"VIEWER_COMPARISON original_sha256="<<viewer_hash<<" identical_sha256="<<sha256(read_regular_file(identical))<<" patched_sha256="<<old_hash<<" original_bytes="<<viewer.size()<<" patched_bytes="<<old_viewer.size()<<" byte_differences="<<differences<<" original_version="<<version_string(original_identity.file_version)<<" patched_version="<<version_string(patched_identity.file_version)<<'\n';
        auto original=start(viewer_path,quote_argument(photo.native()),true),copied=start(identical,quote_argument(photo.native()),true),numeric=start(patched,quote_argument(photo.native()),true);
        const auto until=GetTickCount64()+5000;while((!window_for(original.pid)||!window_for(copied.pid)||!window_for(numeric.pid))&&GetTickCount64()<until)Sleep(25);
        describe_process("qualified_original_after_wait",original);describe_process("identical_copy_after_wait",copied);describe_process(argc==7?"published_P6_copy_after_wait":"numeric_version_copy_after_wait",numeric);
        const bool first=window_for(original.pid)!=nullptr,second=window_for(copied.pid)!=nullptr,third=window_for(numeric.pid)!=nullptr;
        if(first&&second&&third){
            const auto window=window_for(original.pid);require(ShowWindowAsync(window,SW_HIDE)!=FALSE,"request hidden state on the owned original viewer");
            auto deadline=GetTickCount64()+5000;while((GetWindowLongPtrW(window,GWL_STYLE)&WS_VISIBLE)&&GetTickCount64()<deadline)Sleep(25);
            require((GetWindowLongPtrW(window,GWL_STYLE)&WS_VISIBLE)==0&&!window_for(original.pid),"an explicitly hidden application window is not ready even on a service station");
            require(ShowWindowAsync(window,SW_SHOWMAXIMIZED)!=FALSE,"restore the owned viewer's requested visibility");deadline=GetTickCount64()+5000;while(!window_for(original.pid)&&GetTickCount64()<deadline)Sleep(25);
            require(window_for(original.pid)==window,"the restored exact viewer window is ready for its station");pass("explicitly_hidden_window_rejected_by_readiness");
        }
        const bool close_first=close_viewer(original.pid),close_second=close_viewer(copied.pid),close_third=close_viewer(numeric.pid);
        require(first&&second&&third&&close_first&&close_second&&close_third,"original, byte-identical and previous-source windows must be ready for their station and close normally before update testing");pass("original_and_previous_source_window_identity");
    }
    {
        Sandbox s;fs::create_directories(s.root);const auto target=s.root/L"portable.exe",photo=s.root/L"photo \u0424\u043e\u0442\u043e one.bmp";write(target,old_viewer);write(photo,bmp());const auto photo_hash=sha256(read_regular_file(photo));auto parent=start(target,quote_argument(photo.native()),true);Events events;auto request=update_request(target,parent,events,photo);
        for(unsigned kind=0;kind<3;++kind){auto bad=request;if(kind==0)++bad.parent_created;if(kind==1)bad.expected_sha256=std::string(64,'0');if(kind==2)bad.parent_pid=GetCurrentProcessId();reject([&]{execute(s.env,package,bad);},"bad process or file binding accepted");require(WaitForSingleObject(events.ready.h,0)==WAIT_TIMEOUT&&WaitForSingleObject(parent.process.h,0)==WAIT_TIMEOUT,"rejected update must not close or acknowledge parent");}pass("parent_pid_creation_time_hash_binding");
        const std::vector<std::uint8_t> interrupted{0xff,1,7};write(s.root/L"install-transaction.cpv",interrupted);reject([&]{execute(s.env,package,request);},"pending journal accepted before approval");require(read_regular_file(s.root/L"install-transaction.cpv")==interrupted&&sha256(read_regular_file(target))==old_hash&&WaitForSingleObject(events.ready.h,0)==WAIT_TIMEOUT,"preapproval journal and target unchanged");require(DeleteFileW((s.root/L"install-transaction.cpv").c_str())!=FALSE,"remove deliberate journal fixture");pass("pending_recovery_rejected_before_approval");
        auto cancelled=std::async(std::launch::async,[&]{return execute(s.env,package,request);});require(WaitForSingleObject(events.ready.h,20000)==WAIT_OBJECT_0,"ready handshake");require(sha256(read_regular_file(target))==old_hash&&WaitForSingleObject(parent.process.h,0)==WAIT_TIMEOUT,"no application before proceed");reject([&]{cancelled.get();},"cancelled update accepted without proceed");require(sha256(read_regular_file(target))==old_hash&&!fs::exists(s.root/L"install-transaction.cpv")&&WaitForSingleObject(parent.process.h,0)==WAIT_TIMEOUT,"cancellation leaves running old viewer unchanged");pass("readiness_and_cancellation_without_delayed_apply");
        Events go;request=update_request(target,parent,go,photo);auto applied=std::async(std::launch::async,[&]{return execute(s.env,package,request);});require(WaitForSingleObject(go.ready.h,20000)==WAIT_OBJECT_0,"apply ready");require(SetEvent(go.proceed.h)!=FALSE,"apply proceed");require(close_viewer(parent.pid),"bound parent closes through WM_CLOSE");const auto result=applied.get();
        require(result.relaunched_pid&&sha256(read_regular_file(target))==viewer_hash&&photo_reopened(result.relaunched_pid,photo),"portable atomic replacement and same-photo relaunch");require(sha256(read_regular_file(photo))==photo_hash&&!fs::exists(s.root/fs::path(state_filename))&&!query(s.key(L"Software\\RegisteredApplications"),L"Classic Photo Viewer"),"portable update has no install registration and no photo writes");close_viewer(result.relaunched_pid);pass("portable_update_and_same_photo_relaunch");
    }
    {
        Sandbox s;fs::create_directories(s.root);const auto target=s.root/L"portable.exe",photo=s.root/L"rollback photo.bmp";write(target,old_viewer);write(photo,bmp());auto parent=start(target,quote_argument(photo.native()),true);Events events;auto request=update_request(target,parent,events,photo);auto malformed=viewer;
        // Actual loader/initialization failure, beyond injected checkpoints:
        // preserve resource identity but give the test payload a header RVA as
        // entry point. The real signed/qualified inputs remain unchanged.
        put32(malformed,u32(malformed,0x3c)+24+16,1);const auto bad_hash=sha256(malformed);Package bad{{malformed,bad_hash,version,viewer_filename},setup};validate_payload(bad.viewer);
        auto applied=std::async(std::launch::async,[&]{return execute(s.env,bad,request);});require(WaitForSingleObject(events.ready.h,20000)==WAIT_OBJECT_0,"failed-launch ready");SetEvent(events.proceed.h);require(close_viewer(parent.pid),"bound parent closes through WM_CLOSE");reject([&]{applied.get();},"invalid entry point unexpectedly launched");
        const auto reopened=find_viewer(target);require(sha256(read_regular_file(target))==old_hash&&!fs::exists(s.root/L"install-transaction.cpv")&&reopened&&photo_reopened(reopened,photo),"real launch failure restores bytes and reopens previous photo");close_viewer(reopened);pass("real_launch_failure_rolls_back_and_reopens_previous_viewer");
    }
    {
        Sandbox s;execute(s.env,old,install);const auto target=s.root/fs::path(viewer_filename);auto parent=start(target,L"",true);Events events;auto request=update_request(target,parent,events);auto applied=std::async(std::launch::async,[&]{return execute(s.env,package,request);});require(WaitForSingleObject(events.ready.h,20000)==WAIT_OBJECT_0,"installed update ready");SetEvent(events.proceed.h);require(close_viewer(parent.pid),"bound parent closes through WM_CLOSE");auto result=applied.get();const auto state=decode_state(snapshot(s.root));require(state.version==version&&state.associations&&sha256(read_regular_file(s.root/fs::path(setup_filename)))==setup_hash&&query(s.key(L"Software\\RegisteredApplications"),L"Classic Photo Viewer").has_value(),"installed update preserves options and updates setup/version");close_viewer(result.relaunched_pid);pass("installed_update_and_blank_relaunch");
    }
    {
        Staging staging(setup,setup_hash);Events events;FILETIME created{},ended{},kernel{},user{};require(GetProcessTimes(GetCurrentProcess(),&created,&ended,&kernel,&user)!=FALSE,"unbound cleanup fixture process time");
        ViewerCleanupRequest request;request.setup_pid=GetCurrentProcessId();request.setup_created=(std::uint64_t(created.dwHighDateTime)<<32)|created.dwLowDateTime;request.setup_sha256=setup_hash;request.staging_token=staging.id;request.ready_event=events.ready_name;request.committed_event=events.proceed_name;
        std::wstring command;for(const auto& argument:viewer_cleanup_arguments(request)){if(!command.empty())command+=L' ';command+=quote_argument(argument);}
        auto viewer_process=start(viewer_path,command,true);require(close_viewer(viewer_process.pid),"unbound cleanup viewer closes normally after its worker rejects");require(wait(viewer_process)==0,"unbound cleanup does not change normal viewer shutdown");
        require(WaitForSingleObject(events.ready.h,0)==WAIT_TIMEOUT&&sha256(read_regular_file(staging.path))==setup_hash,"unbound parent cannot acknowledge or delete private staging");
        const auto marker=read_regular_file(staging.marker);require(std::string(marker.begin(),marker.end())==staging_marker(staging.id,setup_hash),"rejected cleanup preserves the exact marker");pass("viewer_cleanup_rejects_unbound_parent");
    }
    {
        Sandbox s;fs::create_directories(s.root);const auto target=s.root/L"portable.exe",photo=s.root/L"production setup photo.bmp";write(target,old_viewer);write(photo,bmp());auto parent=start(target,quote_argument(photo.native()),true);Events events;Staging staging(setup,setup_hash);auto request=update_request(target,parent,events,photo);request.setup_sha256=setup_hash;request.staging_token=staging.id;
        const auto registration_before=query(L"Software\\RegisteredApplications",L"Classic Photo Viewer");
        const auto original_marker=staging_marker(staging.id,setup_hash);auto corrupt=original_marker;corrupt[0]='X';write(staging.marker,{reinterpret_cast<const std::uint8_t*>(corrupt.data()),corrupt.size()});
        require(capture(staging.path,update_command(request)).first==2&&WaitForSingleObject(events.ready.h,0)==WAIT_TIMEOUT&&WaitForSingleObject(parent.process.h,0)==WAIT_TIMEOUT,"production staging marker rejection before readiness");
        require(fs::exists(staging.path)&&sha256(read_regular_file(target))==old_hash,"bad staging marker leaves package and viewer intact");write(staging.marker,{reinterpret_cast<const std::uint8_t*>(original_marker.data()),original_marker.size()});
        require(capture(setup_path,update_command(request)).first==2&&sha256(read_regular_file(setup_path))==setup_hash,"production refuses cleanup of a manual/nonstaged setup");pass("production_staging_identity_rejections");
        // Simulate a scanner retaining the marker briefly after Setup exits.
        // Allow deletion, while delaying removal of the directory entry.
        Handle observer(CreateFileW(staging.marker.c_str(),FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        require(observer.h!=INVALID_HANDLE_VALUE,"observe shared staging marker");
        CleanupLog cleanup_log;auto installer=start(staging.path,update_command(request),false,cleanup_log.output.h);require(WaitForSingleObject(events.ready.h,25000)==WAIT_OBJECT_0,"production setup ready");require(sha256(read_regular_file(target))==old_hash,"production setup waits for proceed");require(SetEvent(events.proceed.h)!=FALSE,"production setup proceed");require(close_viewer(parent.pid),"bound parent closes through WM_CLOSE");const auto installer_exit=wait(installer,60000);
        Sleep(300);
        observer=Handle();
        cleanup_log.finish();require(installer_exit==0,"production setup applied");installer.thread=Handle();installer.process=Handle();
        const auto reopened=find_viewer(target);require(reopened&&photo_reopened(reopened,photo)&&sha256(read_regular_file(target))==viewer_hash,"production setup exact update and photo relaunch");
        const auto cleanup_deadline=GetTickCount64()+15000;while((staging_pending(staging.path)||staging_pending(staging.marker)||staging_pending(staging.directory))&&GetTickCount64()<cleanup_deadline)Sleep(25);
        describe_cleanup_path("setup",staging.path);describe_cleanup_path("marker",staging.marker);describe_cleanup_path("directory",staging.directory);
        require(!fs::exists(staging.path)&&!fs::exists(staging.marker)&&!fs::exists(staging.directory),"production setup removes only its exact downloaded staging files");
        require(query(L"Software\\RegisteredApplications",L"Classic Photo Viewer")==registration_before&&!fs::exists(s.root/fs::path(state_filename))&&!fs::exists(s.root/fs::path(thumbnail_filename)),"production portable update remains viewer-only and leaves actual registration untouched");close_viewer(reopened);pass("production_setup_update_relaunch_and_staging_cleanup");
    }
    {
        Sandbox s;fs::create_directories(s.root);auto exported=start(fixture_path,L"--fixture-export --fixture-nonce "+wide(s.id));require(wait(exported)==0,"isolated fixture payload export");const auto fixture_viewer=read_regular_file(s.root/L"fixture-viewer.exe"),fixture_setup=read_regular_file(fixture_path);const auto fixture_hash=sha256(fixture_viewer);const auto fixture_version=inspect_pe(fixture_viewer).file_version;
        Package fixture_package{{fixture_viewer,fixture_hash,fixture_version,viewer_filename},fixture_setup};execute(s.env,fixture_package,install);require(DeleteFileW((s.root/L"fixture-viewer.exe").c_str())!=FALSE,"remove exported test payload");
        const auto temporary_before=uninstall_directories();CleanupLog cleanup_log(L"uninstall-cleanup.txt");auto child=start(s.root/fs::path(setup_filename),L"--uninstall --quiet --fixture-nonce "+wide(s.id),false,cleanup_log.output.h);require(wait(child,45000)==0,"installed self-uninstaller handoff");const auto worker_directory=wait_uninstall_worker(cleanup_log.finish());
        require(!fs::exists(s.root/fs::path(state_filename))&&!fs::exists(s.root/fs::path(viewer_filename))&&!fs::exists(s.root/fs::path(setup_filename))&&!query(s.key(L"Software\\matedwq\\ClassicPhotoViewer"),L"InstallOwner"),"real worker removed owned installed setup, viewer and registry");
        const auto temporary_after=uninstall_directories();auto expected=temporary_before;expected.insert(worker_directory);
        require(temporary_after==temporary_before||temporary_after==expected,"self-uninstall touches only its bound temporary directory");
        if(temporary_after==temporary_before)uninstall_observation.outcome="removed";
        else{
            const auto worker=worker_directory/fs::path(setup_filename);describe_cleanup_path("uninstall_worker",worker);describe_cleanup_path("uninstall_directory",worker_directory);
            const auto attributes=GetFileAttributesW(worker_directory.c_str());require(attributes!=INVALID_FILE_ATTRIBUTES&&(attributes&FILE_ATTRIBUTE_DIRECTORY)&&!(attributes&FILE_ATTRIBUTE_REPARSE_POINT),"retained worker directory is regular");
            std::vector<fs::path> entries;for(const auto& entry:fs::directory_iterator(worker_directory))entries.push_back(entry.path());require(entries==std::vector<fs::path>{worker},"retained temporary directory contains only the exact worker");
            const auto retained=read_regular_file(worker);require(retained==fixture_setup,"retained temporary worker matches the executed installer fixture byte for byte");
            uninstall_observation.outcome="retained_exact_worker";const auto name=worker_directory.filename().native();uninstall_observation.directory=std::string(name.begin(),name.end());uninstall_observation.hash=sha256(retained);uninstall_observation.bytes=retained.size();
            std::cout<<"Self-uninstall temporary worker was retained after exit; exact fixture identity verified. This is not automatic Temp cleanup.\n";
            require(DeleteFileW(worker.c_str())!=FALSE&&RemoveDirectoryW(worker_directory.c_str())!=FALSE,"qualification parent removes only its verified retained fixture");uninstall_observation.retained_fixture_removed=true;
        }
        require(uninstall_observation.process_exited&&uninstall_directories()==temporary_before,"qualification preserves the original temporary-directory inventory");pass("real_self_uninstall_handoff");
    }
    if(complete.thumbnail){
        std::vector<std::wstring> eligible;for(const auto& entry:cpv::registered_formats)if(entry.thumbnail_eligible)eligible.emplace_back(entry.extension);std::sort(eligible.begin(),eligible.end());require(eligible.size()>=2,"qualified thumbnail extensions enabled by P7 build");
        const auto class_key=L"Software\\Classes\\CLSID\\"+std::wstring(thumbnail_clsid);
        auto slot=[](std::wstring_view extension){return L"Software\\Classes\\"+std::wstring(extension)+L"\\shellex\\"+std::wstring(thumbnail_slot);};
        {
            Sandbox s;const auto foreign=str(L"{01234567-89AB-CDEF-0123-456789ABCDEF}");set(s.key(slot(eligible[0])),L"",foreign);
            const auto installed=execute(s.env,complete,install);const auto state=decode_state(snapshot(s.root));
            require(state.schema==2&&state.components==(viewer_component|thumbnail_component)&&state.files.size()==3&&sha256(read_regular_file(s.root/fs::path(thumbnail_filename)))==thumbnail_hash,"fresh default optional component installed exactly");
            auto owned=eligible;owned.erase(owned.begin());require(state.thumbnail_extensions==owned&&installed.skipped_thumbnails==std::vector<std::wstring>{eligible[0]},"deterministic owned extensions exclude foreign provider");
            require(query(s.key(slot(eligible[0])),L"")==foreign&&query(s.key(class_key+L"\\InprocServer32"),L"")==str((s.root/fs::path(thumbnail_filename)).native())&&query(s.key(class_key+L"\\InprocServer32"),L"ThreadingModel")==str(L"Apartment"),"COM class and foreign provider identity");
            require(!query(s.key(class_key),L"DisableProcessIsolation")&&!query(s.key(class_key+L"\\InprocServer32"),L"DisableProcessIsolation"),"default isolated hosting retained");
            for(const auto& extension:owned)require(query(s.key(slot(extension)),L"")==str(thumbnail_clsid),"qualified extension points to owned class");
            require(DeleteFileW((s.root/fs::path(thumbnail_filename)).c_str())!=FALSE,"missing optional component fixture");execute(s.env,complete,refresh);require(sha256(read_regular_file(s.root/fs::path(thumbnail_filename)))==thumbnail_hash,"repair restores selected DLL without claiming foreign slot");
            const auto before=snapshot(s.root);reject([&]{execute(s.env,package,refresh);},"selected component silently removed by incomplete package");owned_unchanged(s,before);
            set(s.key(slot(owned[0])),L"",foreign);const auto repaired=execute(s.env,complete,refresh);require(repaired.skipped_thumbnails.size()==2&&query(s.key(slot(owned[0])),L"")==foreign,"externally changed slot is preserved and released from ownership");
            execute(s.env,complete,uninstall);require(!fs::exists(s.root/fs::path(thumbnail_filename))&&!query(s.key(class_key),L"")&&!query(s.key(class_key+L"\\InprocServer32"),L"")&&query(s.key(slot(eligible[0])),L"")==foreign&&query(s.key(slot(owned[0])),L"")==foreign,"uninstall removes only owned DLL/class/slots and exposes lower-hive fallback");pass("thumbnail_install_repair_foreign_coexistence_and_uninstall");
        }
        {
            Sandbox s;auto off=install;off.thumbnails=false;off.associations=false;execute(s.env,complete,off);
            auto state=decode_state(snapshot(s.root));require(state.components==viewer_component&&!state.associations&&!fs::exists(s.root/fs::path(thumbnail_filename)),"explicit independent component opt-outs stored");
            execute(s.env,complete,refresh);require(decode_state(snapshot(s.root)).components==viewer_component,"repair preserves thumbnail opt-out");
            auto on=install;on.thumbnails=true;execute(s.env,complete,on);state=decode_state(snapshot(s.root));require(state.components==3&&!state.associations&&query(s.key(class_key),L"").has_value()&&!query(s.key(L"Software\\RegisteredApplications"),L"Classic Photo Viewer"),"manage enables only the explicitly selected component");
            execute(s.env,complete,off);state=decode_state(snapshot(s.root));require(state.components==viewer_component&&state.thumbnail_extensions.empty()&&!fs::exists(s.root/fs::path(thumbnail_filename))&&!query(s.key(class_key),L""),"manage disables component and exact owned registration");
            execute(s.env,complete,install);require(decode_state(snapshot(s.root)).components==viewer_component,"later same-version upgrade preserves stored opt-out");pass("thumbnail_component_consent_and_optout_preservation");
        }
        {
            Sandbox s;
            auto configure=install;configure.thumbnails=true;configure.associations_selected=true;
            AssociationSet subset;
            for(std::size_t i=0;i<cpv::registered_formats.size();++i){
                auto ext=cpv::registered_formats[i].extension;
                if(ext==L".jpg"||ext==L".avif")subset.set(i);
            }
            require(subset.count()==2,"distinct JPG and AVIF test entries");
            auto check=[&](AssociationSet expected){
                const auto options=installed_options(s.env);
                require(options&&options->selected_formats==expected&&options->thumbnails,"association set persists separately from thumbnails");
                for(std::size_t i=0;i<cpv::registered_formats.size();++i){
                    const auto ext=std::wstring(cpv::registered_formats[i].extension);
                    const bool enabled=expected.test(i);
                    require(query(s.key(L"Software\\matedwq\\ClassicPhotoViewer\\Capabilities\\FileAssociations"),ext.c_str()).has_value()==enabled,"exact capabilities selection");
                    require(query(s.key(L"Software\\Classes\\"+ext+L"\\OpenWithProgids"),L"ClassicPhotoViewer.Image").has_value()==enabled,"exact Open With selection");
                    require(query(s.key(L"Software\\Classes\\Applications\\ClassicPhotoViewer.exe\\SupportedTypes"),ext.c_str()).has_value()==enabled,"exact supported type selection");
                }
            };
            configure.selected_formats=subset;execute(s.env,complete,configure);check(subset);
            execute(s.env,complete,refresh);check(subset);
            execute(s.env,complete,install);check(subset);
            configure.selected_formats=AssociationSet{};execute(s.env,complete,configure);check({});
            configure.selected_formats=all_associations();execute(s.env,complete,configure);check(all_associations());
            execute(s.env,complete,uninstall);
            pass("per_extension_associations_repair_clear_all_and_select_all");
        }
        {
            Sandbox s;const auto foreign=str(L"another class owner");set(s.key(class_key),L"",foreign);reject([&]{execute(s.env,complete,install);},"foreign CLSID claimed");require(query(s.key(class_key),L"")==foreign&&!fs::exists(s.root/fs::path(state_filename))&&!fs::exists(s.root/fs::path(viewer_filename)),"CLSID collision leaves all foreign state intact");pass("thumbnail_class_collision_rejected");
        }
        {
            Sandbox s;const auto foreign=str(L"keep this thumbnail handler");set(s.key(slot(eligible[0])),L"",foreign);s.env.inject([](Checkpoint point){if(point==Checkpoint::before_state)throw std::runtime_error("fail after all component registration");});reject([&]{execute(s.env,complete,install);},"partial thumbnail registration not rolled back");s.env.inject({});
            require(!fs::exists(s.root/fs::path(state_filename))&&!fs::exists(s.root/fs::path(thumbnail_filename))&&!fs::exists(s.root/fs::path(viewer_filename))&&!query(s.key(class_key),L"")&&query(s.key(slot(eligible[0])),L"")==foreign,"failed fresh registration restores prior foreign slot and removes exact new files");pass("thumbnail_partial_registration_rollback");
        }
        {
            Sandbox s;auto no=install;no.associations=false;execute(s.env,old,no);auto legacy=decode_state(snapshot(s.root));
            bool modified=false;for(auto& value:legacy.registry)if(value.name==L"ModifyPath"){value.data=str(quote_argument((s.root/fs::path(setup_filename)).native())+L" --repair");set(s.key(value.key),value.name.c_str(),value.data);modified=true;}require(modified,"legacy ModifyPath fixture");
            const auto legacy_bytes=install_schema1_fixture(legacy);write(s.root/fs::path(state_filename),legacy_bytes);require(decode_state(snapshot(s.root)).schema==1,"actual legacy ownership schema present");
            s.env.inject([](Checkpoint point){if(point==Checkpoint::before_state)throw std::runtime_error("migration failure after files and registry");});reject([&]{execute(s.env,complete,install);},"schema1 migration rollback");s.env.inject({});owned_unchanged(s,legacy_bytes);
            const auto target=s.root/fs::path(viewer_filename);auto parent=start(target,L"",true);Events events;auto request=update_request(target,parent,events);auto updated=std::async(std::launch::async,[&]{return execute(s.env,complete,request);});require(WaitForSingleObject(events.ready.h,20000)==WAIT_OBJECT_0,"legacy automatic update ready");SetEvent(events.proceed.h);require(close_viewer(parent.pid),"legacy parent closes through WM_CLOSE");const auto result=updated.get();const auto migrated=decode_state(snapshot(s.root));
            require(migrated.schema==2&&migrated.components==viewer_component&&!migrated.associations&&migrated.owner==legacy.owner&&!fs::exists(s.root/fs::path(thumbnail_filename))&&!query(s.key(class_key),L""),"P6 automatic migration preserves viewer-only selection and owner");require(close_viewer(result.relaunched_pid),"migrated viewer closes normally");pass("schema1_atomic_migration_and_viewer_only_automatic_update");
        }
        const auto old_thumbnail=older(thumbnail,old_version);const auto old_thumbnail_hash=sha256(old_thumbnail);auto previous_component=old;previous_component.thumbnail=Payload{old_thumbnail,old_thumbnail_hash,old_version,thumbnail_filename};
        {
            Sandbox s;execute(s.env,previous_component,install);const auto before=snapshot(s.root);Handle locked(CreateFileW((s.root/fs::path(thumbnail_filename)).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));require(locked.h!=INVALID_HANDLE_VALUE,"explicit non-delete-sharing provider lock");
            reject([&]{execute(s.env,complete,install);},"locked provider upgrade accepted");owned_unchanged(s,before);
            auto off=install;off.thumbnails=false;reject([&]{execute(s.env,previous_component,off);},"locked provider component removal accepted");owned_unchanged(s,before);
            reject([&]{execute(s.env,previous_component,uninstall);},"locked provider uninstall accepted");owned_unchanged(s,before);locked=Handle();execute(s.env,complete,install);require(decode_state(snapshot(s.root)).components==3&&sha256(read_regular_file(s.root/fs::path(thumbnail_filename)))==thumbnail_hash,"retry preserves opt-in and updates after explicit lock released");pass("thumbnail_forced_lock_upgrade_removal_uninstall_rollback");
        }
        {
            // A host may keep using the old mapping while Setup changes the
            // directory entry. Release it only after the filesystem phase.
            for(const bool remove:{false,true}){
                Sandbox s;execute(s.env,previous_component,install);
                const auto provider=s.root/thumbnail_filename;
                Module mapped{LoadLibraryW(provider.c_str())};
                require(mapped.value&&GetProcAddress(mapped.value,"DllGetClassObject"),"real provider image mapping");
                s.env.inject([&](Checkpoint point){
                    if(point!=Checkpoint::registry_write||!mapped.value)return;
                    require(remove?!fs::exists(provider):sha256(read_regular_file(provider))==thumbnail_hash,"provider replaced while mapped");
                    require(GetProcAddress(mapped.value,"DllGetClassObject")!=nullptr,"previous mapping remains valid");
                    mapped.release();
                });
                auto result=execute(s.env,complete,remove?uninstall:install);
                require(!mapped.value&&!result.provider_pending,"old mapped provider retired after host release");
                if(remove)require(!fs::exists(s.root)&&!query(s.key(class_key),L""),"provider and all owned files removed");
                else{
                    require(decode_state(snapshot(s.root)).version==version,"mapped upgrade version");
                    for(const auto& e:fs::directory_iterator(s.root)){
                        const auto name=e.path().filename().native();
                        require(!name.starts_with(L"~RF")&&!name.starts_with(L".cpv-"),"unwanted provider replacement artifact");
                    }
                }
                pass(remove?"thumbnail_real_mapped_uninstall_supported":"thumbnail_real_mapped_upgrade_supported");
            }
        }
        require(sha256(read_regular_file(thumbnail_path))==thumbnail_hash,"qualified provider input remains immutable");
    }
    {
        Sandbox s;
        auto compact=complete;
        compact.uninstaller=Payload{remover,removal_hash,version,uninstall_filename};
        constexpr auto app=L"Software\\matedwq\\ClassicPhotoViewer";
        execute(s.env,complete,install);
        const auto legacy=snapshot(s.root);
        for(auto point:{Checkpoint::first_file,Checkpoint::registry_write,Checkpoint::before_state}){
            s.env.inject([point](Checkpoint where){if(where==point)throw std::runtime_error("migration interrupted");});
            reject([&]{execute(s.env,compact,install);},"interrupted migration succeeded");
            owned_unchanged(s,legacy);
            require(!query(s.key(app),L"InstallState")&&!fs::exists(s.root/uninstall_filename),"partial migration left data");
        }
        s.env.inject({});
        execute(s.env,compact,install);
        const auto data=query(s.key(app),L"InstallState");
        require(data&&data->type==REG_BINARY&&decode_state(data->bytes).schema==3&&
            !fs::exists(s.root/state_filename)&&!fs::exists(s.root/setup_filename)&&read_regular_file(s.root/uninstall_filename)==remover,
            "compact installation must retire legacy state and Setup");
        auto damaged=*data;damaged.bytes.back()^=1;
        set(s.key(app),L"InstallState",damaged);
        reject([&]{execute(s.env,compact,uninstall);},"damaged state accepted");
        set(s.key(app),L"InstallState",*data);
        s.env.inject([](Checkpoint where){if(where==Checkpoint::before_state)throw std::runtime_error("uninstall interrupted");});
        reject([&]{execute(s.env,compact,uninstall);},"interrupted compact uninstall succeeded");
        require(query(s.key(app),L"InstallState")==data&&read_regular_file(s.root/uninstall_filename)==remover&&
            read_regular_file(s.root/viewer_filename)==viewer,"interrupted compact uninstall failed to roll back");
        s.env.inject({});
        write(s.root/state_filename,std::array<std::uint8_t,3>{1,2,3});
        execute(s.env,compact,uninstall);
        require(!query(s.key(app),L"InstallState")&&!fs::exists(s.root/uninstall_filename)&&
            fs::exists(s.root/state_filename),"uninstall removed foreign state or retained owned data");
        pass("compact_uninstaller_migration_rollback_and_state_integrity");
    }
    if(argc==7)require(sha256(read_regular_file(previous_viewer_path))==old_hash&&sha256(read_regular_file(previous_setup_path))==old_setup_hash,"published P6 inputs remain byte-identical");
    require(sha256(read_regular_file(viewer_path))==viewer_hash&&sha256(read_regular_file(setup_path))==setup_hash,"qualified source EXEs remain immutable");report(complete,old,argc==7);
    std::cout<<"Native Windows isolated installer "<<cases.size()<<" cases / "<<checks<<" checks PASS\n";CoUninitialize();return 0;
}catch(const std::exception& e){std::cerr<<"Installer qualification failed: "<<e.what()<<'\n';CoUninitialize();return 1;}}
