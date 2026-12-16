// Test-only Windows cleanup experiment. Parent takes no paths or switches.
// JSON Lines on stdout; exit 0 means safely completed, not supported semantics.
// ON_CLOSE requires DELETE_ON_CLOSE: Microsoft MS-FSCC 2.4.12:
// https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-fscc/2e860264-018a-47b3-8555-565a13b35a45
// https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
#include <array>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace fs=std::filesystem;
constexpr DWORD sharing=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
constexpr wchar_t prefix[]=L"CPV-CleanupProbe.";
int case_id=-1;const char* role="parent";bool handle_close_failed=false;
std::string json(std::wstring_view value){
    std::string out="\"";for(wchar_t c:value){if(c==L'"'||c==L'\\'){out+='\\';out+=static_cast<char>(c);}else if(c>=32&&c<127)out+=static_cast<char>(c);else{constexpr char h[]="0123456789abcdef";out+="\\u";for(int n=12;n>=0;n-=4)out+=h[(static_cast<unsigned>(c)>>n)&15];}}return out+'"';
}
bool log(const char* operation,bool ok,DWORD error=0,std::uint64_t value=0,const fs::path& path={}){
    const DWORD saved=GetLastError();std::cout<<"{\"role\":\""<<role<<"\",\"case\":"<<case_id<<",\"operation\":\""<<operation<<"\",\"ok\":"<<(ok?"true":"false")<<",\"win32\":"<<error<<",\"value\":"<<value<<",\"path\":"<<json(path.native())<<"}\n";std::cout.flush();SetLastError(saved);return ok;
}
bool observed(const char* operation,BOOL ok,const fs::path& path={}){const DWORD e=ok?0:GetLastError();return log(operation,ok!=FALSE,e,0,path);}
void need(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;Handle()=default;explicit Handle(HANDLE v):h(v){};Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    ~Handle(){close();}explicit operator bool()const{return h&&h!=INVALID_HANDLE_VALUE;}
    void close(){if(*this){const auto old=std::exchange(h,INVALID_HANDLE_VALUE);const BOOL ok=CloseHandle(old);const DWORD e=ok?0:GetLastError();if(!ok)handle_close_failed=true;log("CloseHandle",ok!=FALSE,e,reinterpret_cast<std::uintptr_t>(old));}}
};
fs::path module(){std::array<wchar_t,32768> b{};const DWORD n=GetModuleFileNameW(nullptr,b.data(),static_cast<DWORD>(b.size()));need(log("GetModuleFileName",n&&n<b.size(),n?0:GetLastError(),n),"module path");return std::wstring(b.data(),n);}
fs::path temp(){std::array<wchar_t,32768> b{},full{};const DWORD n=GetTempPathW(static_cast<DWORD>(b.size()),b.data());need(log("GetTempPath",n&&n<b.size(),n?0:GetLastError(),n),"temporary path");const DWORD m=GetLongPathNameW(b.data(),full.data(),static_cast<DWORD>(full.size()));need(log("GetLongPathName.temp",m&&m<full.size(),m?0:GetLastError(),m),"long temporary path");auto p=fs::path(std::wstring(full.data(),m)).lexically_normal();if(p.filename().empty()&&p!=p.root_path())p=p.parent_path();return p;}
bool nonce_valid(std::wstring_view n){return n.size()==32&&n.find_first_not_of(L"0123456789abcdef")==n.npos;}
std::wstring nonce(){std::array<unsigned char,16>b{};const auto status=BCryptGenRandom(nullptr,b.data(),static_cast<ULONG>(b.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG);need(log("BCryptGenRandom",status>=0,0,static_cast<std::uint32_t>(status)),"nonce");std::wstring s;for(auto c:b){s+=L"0123456789abcdef"[c>>4];s+=L"0123456789abcdef"[c&15];}return s;}
struct Security {
    PSECURITY_DESCRIPTOR descriptor{};SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES),nullptr,FALSE};
    Security(){
        Handle token;need(observed("OpenProcessToken",OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token.h)),"token");DWORD n=0;const BOOL first=GetTokenInformation(token.h,TokenUser,nullptr,0,&n);const DWORD error=first?0:GetLastError();log("GetTokenInformation.size",first!=FALSE,error,n);need(!first&&error==ERROR_INSUFFICIENT_BUFFER&&n&&n<16384,"token size");
        std::vector<std::uint8_t>b(n);need(observed("GetTokenInformation",GetTokenInformation(token.h,TokenUser,b.data(),n,&n)),"token user");LPWSTR sid=nullptr;need(observed("ConvertSidToStringSid",ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(b.data())->User.Sid,&sid)),"SID");const std::wstring owner(sid);LocalFree(sid);
        const auto s=L"O:"+owner+L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;"+owner+L")";need(observed("ConvertSecurityDescriptor",ConvertStringSecurityDescriptorToSecurityDescriptorW(s.c_str(),SDDL_REVISION_1,&descriptor,nullptr)),"private security");attributes.lpSecurityDescriptor=descriptor;
    }
    ~Security(){if(descriptor)LocalFree(descriptor);}
};
BY_HANDLE_FILE_INFORMATION info(HANDLE h,bool directory){BY_HANDLE_FILE_INFORMATION i{};need(observed("GetFileInformationByHandle",GetFileInformationByHandle(h,&i)),"file identity");need(!(i.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&bool(i.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==directory&&(directory||i.nNumberOfLinks==1),"regular owned object");return i;}
bool same(const BY_HANDLE_FILE_INFORMATION&a,const BY_HANDLE_FILE_INFORMATION&b){return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&a.nFileIndexLow==b.nFileIndexLow;}
HANDLE opened(const fs::path&p,DWORD access,DWORD flags,SECURITY_ATTRIBUTES*sa=nullptr){const auto h=CreateFileW(p.c_str(),access,sharing,sa,OPEN_EXISTING,flags|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);const DWORD e=h==INVALID_HANDLE_VALUE?GetLastError():0;log("CreateFile",h!=INVALID_HANDLE_VALUE,e,flags,p);return h;}
// 0 absent, 1 present, 2 inaccessible: errors are never treated as deletion.
int exists(const fs::path&p,const char*when){const DWORD a=GetFileAttributesW(p.c_str()),e=a==INVALID_FILE_ATTRIBUTES?GetLastError():0;log(when,a!=INVALID_FILE_ATTRIBUTES,e,a,p);return a!=INVALID_FILE_ATTRIBUTES?1:(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND?0:2);}
bool arm(HANDLE h,const fs::path&p){struct {DWORD flags;} data{0x1|0x2|0x8};return observed("SetDispositionEx.DELETE_POSIX_ON_CLOSE",SetFileInformationByHandle(h,static_cast<FILE_INFO_BY_HANDLE_CLASS>(21),&data,sizeof(data)),p);}
std::uintptr_t number(std::wstring_view s){need(!s.empty()&&s.size()<=20,"numeric handle");std::uintptr_t n=0;for(auto c:s){need(c>=L'0'&&c<=L'9'&&n<=(std::numeric_limits<std::uintptr_t>::max()-static_cast<unsigned>(c-L'0'))/10,"numeric handle");n=n*10+static_cast<unsigned>(c-L'0');}return n;}
std::wstring arg(HANDLE h){return std::to_wstring(reinterpret_cast<std::uintptr_t>(h));}
int child(int argc,wchar_t**argv){
    role="child";need(argc==8&&nonce_valid(argv[2]),"strict child arguments");const auto index=number(argv[3]);need(index<6,"case number");case_id=static_cast<int>(index);const auto self=module();const auto directory=self.parent_path(),root=directory.parent_path();
    need(self.filename()==L"probe.exe"&&directory.filename()==(L"case-"+std::to_wstring(case_id))&&root.filename()==(std::wstring(prefix)+argv[2])&&root.parent_path().lexically_normal()==temp(),"owned self-copy path");
    HANDLE ready=reinterpret_cast<HANDLE>(number(argv[4])),go=reinterpret_cast<HANDLE>(number(argv[5])),file=reinterpret_cast<HANDLE>(number(argv[6])),dir=reinterpret_cast<HANDLE>(number(argv[7]));
    std::array<HANDLE,4>handles{ready,go,file,dir};for(std::size_t i=0;i<handles.size();++i){need(handles[i]&&handles[i]!=INVALID_HANDLE_VALUE,"real inherited handle");for(std::size_t j=0;j<i;++j)need(handles[i]!=handles[j],"distinct inherited handles");DWORD flags=0;need(observed("GetHandleInformation",GetHandleInformation(handles[i],&flags))&&(flags&HANDLE_FLAG_INHERIT),"inherited handle flag");}
    (void)info(file,false);(void)info(dir,true);std::array<wchar_t,32768> actual{};const DWORD n=GetFinalPathNameByHandleW(file,actual.data(),static_cast<DWORD>(actual.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);need(log("GetFinalPathNameByHandle",n&&n<actual.size(),n?0:GetLastError(),n),"inherited file path");
    auto normalized=std::wstring(actual.data(),n);if(normalized.starts_with(L"\\\\?\\"))normalized.erase(0,4);need(_wcsicmp(normalized.c_str(),self.c_str())==0,"inherited handle refers to this exact executable");
    need(observed("SetEvent.ready",SetEvent(ready)),"ready event");const DWORD wait=WaitForSingleObject(go,10000);need(log("WaitForSingleObject.go",wait==WAIT_OBJECT_0,wait==WAIT_FAILED?GetLastError():0,wait),"bounded child release");
    log("NormalReturn.leave_file_and_directory_to_process_teardown",true,0,2);return 0;
}
struct Attributes {
    std::vector<std::uint8_t> bytes;LPPROC_THREAD_ATTRIBUTE_LIST list{};
    explicit Attributes(std::vector<HANDLE>&handles){SIZE_T n=0;const BOOL first=InitializeProcThreadAttributeList(nullptr,1,0,&n);const DWORD e=first?0:GetLastError();log("InitializeAttributeList.size",first!=FALSE,e,n);need(!first&&e==ERROR_INSUFFICIENT_BUFFER&&n&&n<65536,"attribute size");bytes.resize(n);list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes.data());need(observed("InitializeAttributeList",InitializeProcThreadAttributeList(list,1,0,&n)),"attributes");need(observed("UpdateAttributeList.exact_handles",UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles.data(),handles.size()*sizeof(HANDLE),nullptr,nullptr)),"exact inherited handle list");}
    ~Attributes(){if(list)DeleteProcThreadAttributeList(list);}
};
bool launch(const fs::path&file,const fs::path&outside,const std::wstring&id,Handle&owned_file,Handle&owned_dir){
    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES),nullptr,TRUE};Handle ready(CreateEventW(&inherit,TRUE,FALSE,nullptr));need(log("CreateEvent.ready",bool(ready),ready?0:GetLastError()),"ready");Handle go(CreateEventW(&inherit,TRUE,FALSE,nullptr));need(log("CreateEvent.go",bool(go),go?0:GetLastError()),"go");
    Handle read,write;need(observed("CreatePipe.trace",CreatePipe(&read.h,&write.h,&inherit,65536)),"trace pipe");need(observed("SetHandleInformation.read_private",SetHandleInformation(read.h,HANDLE_FLAG_INHERIT,0)),"read pipe private");Handle input(CreateFileW(L"NUL",GENERIC_READ,sharing,&inherit,OPEN_EXISTING,0,nullptr));need(log("CreateFile.NUL",bool(input),input?0:GetLastError()),"stdin");
    std::vector<HANDLE>handles{ready.h,go.h,owned_file.h,owned_dir.h,write.h,input.h};Attributes attributes(handles);STARTUPINFOEXW startup{};startup.StartupInfo.cb=sizeof(startup);startup.StartupInfo.dwFlags=STARTF_USESTDHANDLES;startup.StartupInfo.hStdInput=input.h;startup.StartupInfo.hStdOutput=startup.StartupInfo.hStdError=write.h;startup.lpAttributeList=attributes.list;
    auto command=L"\""+file.native()+L"\" --child "+id+L" "+std::to_wstring(case_id)+L" "+arg(ready.h)+L" "+arg(go.h)+L" "+arg(owned_file.h)+L" "+arg(owned_dir.h);PROCESS_INFORMATION process{};
    const BOOL created=CreateProcessW(file.c_str(),command.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,outside.c_str(),&startup.StartupInfo,&process);const DWORD error=created?0:GetLastError();log("CreateProcess",created!=FALSE,error,process.dwProcessId,file);write.close();input.close();
    if(!created)return false;Handle process_handle(process.hProcess),thread(process.hThread);thread.close();HANDLE waits[]{ready.h,process_handle.h};const DWORD ready_wait=WaitForMultipleObjects(2,waits,FALSE,10000);log("WaitForMultipleObjects.ready_or_exit",ready_wait==WAIT_OBJECT_0,ready_wait==WAIT_FAILED?GetLastError():0,ready_wait);
    owned_file.close();owned_dir.close();exists(file,"BeforeChildExit.file");exists(file.parent_path(),"BeforeChildExit.directory");const DWORD alive=WaitForSingleObject(process_handle.h,0);log("BeforeChildExit.process_active",alive==WAIT_TIMEOUT,alive==WAIT_FAILED?GetLastError():0,alive);need(observed("SetEvent.go",SetEvent(go.h)),"release child");
    DWORD wait=WaitForSingleObject(process_handle.h,12000);log("WaitForSingleObject.child_exit",wait==WAIT_OBJECT_0,wait==WAIT_FAILED?GetLastError():0,wait);bool timed_out=wait!=WAIT_OBJECT_0;
    if(timed_out){observed("TerminateProcess.owned_timed_out_child",TerminateProcess(process_handle.h,90));wait=WaitForSingleObject(process_handle.h,5000);log("WaitForSingleObject.after_termination",wait==WAIT_OBJECT_0,wait==WAIT_FAILED?GetLastError():0,wait);}
    DWORD exit=STILL_ACTIVE;need(observed("GetExitCodeProcess",GetExitCodeProcess(process_handle.h,&exit)),"child exit code");log("ChildExitCode",exit==0,0,exit);DWORD available=0;need(observed("PeekNamedPipe.trace",PeekNamedPipe(read.h,nullptr,0,nullptr,&available,nullptr))&&available<32768,"bounded child trace");
    if(available){std::vector<char>trace(available);DWORD count=0;need(observed("ReadFile.child_trace",ReadFile(read.h,trace.data(),available,&count,nullptr))&&count==available,"complete child trace");std::cout.write(trace.data(),count);std::cout.flush();}
    need(!timed_out&&wait==WAIT_OBJECT_0&&ready_wait==WAIT_OBJECT_0&&exit==0,"child must acknowledge, return normally and release inherited handles");return true;
}
struct Case {const char*name;bool file_doc,file_ex;unsigned directory_mode;};
constexpr std::array<Case,6>cases{{{"baseline",false,false,0},{"file_delete_on_close",true,false,0},{"file_doc_posix_on_close",true,true,0},{"on_close_without_doc_control",false,true,0},{"directory_empty_doc_posix",true,true,1},{"directory_populated_doc_posix",true,true,2}}};
bool clean(const fs::path&p,const BY_HANDLE_FILE_INFORMATION&expected,bool directory){
    if(exists(p,"ParentCleanup.inspect")==0)return true;Handle h(opened(p,FILE_READ_ATTRIBUTES,directory?FILE_FLAG_BACKUP_SEMANTICS:0));need(bool(h)&&same(info(h.h,directory),expected),"cleanup refuses changed/replaced objects");h.close();return observed(directory?"ParentCleanup.RemoveDirectory":"ParentCleanup.DeleteFile",directory?RemoveDirectoryW(p.c_str()):DeleteFileW(p.c_str()),p);
}
int parent(){
    const auto source=module(),temporary=temp();Security security;const auto id=nonce();const auto root=temporary/(std::wstring(prefix)+id);need(observed("CreateDirectory.private_root",CreateDirectoryW(root.c_str(),&security.attributes),root),"fresh private root");
    Handle root_guard(opened(root,FILE_LIST_DIRECTORY|READ_CONTROL,FILE_FLAG_BACKUP_SEMANTICS));need(bool(root_guard),"root handle");const auto root_id=info(root_guard.h,true);bool all=true;
    for(std::size_t n=0;n<cases.size();++n){case_id=static_cast<int>(n);const auto&c=cases[n];std::cout<<"{\"case\":"<<n<<",\"name\":\""<<c.name<<"\",\"operation\":\"CaseBegin\"}\n";
        const auto directory=root/(L"case-"+std::to_wstring(n)),copy=directory/L"probe.exe";need(observed("CreateDirectory.case",CreateDirectoryW(directory.c_str(),&security.attributes),directory),"fresh case");Handle identity(opened(directory,FILE_READ_ATTRIBUTES,FILE_FLAG_BACKUP_SEMANTICS));const auto dir_id=info(identity.h,true);identity.close();BY_HANDLE_FILE_INFORMATION file_id{};bool copied=false,launched=false,admitted=true;
        Handle dir,file;security.attributes.bInheritHandle=TRUE;
        try{
            if(c.directory_mode==1){dir.h=opened(directory,FILE_LIST_DIRECTORY|DELETE,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_DELETE_ON_CLOSE,&security.attributes);admitted=bool(dir)&&arm(dir.h,directory);}
            if(admitted){const BOOL ok=CopyFileW(source.c_str(),copy.c_str(),TRUE);const DWORD e=ok?0:GetLastError();log("CopyFile.only_own_module",ok!=FALSE,e,0,copy);admitted=ok!=FALSE;copied=ok!=FALSE;}
            if(copied){Handle snapshot(opened(copy,FILE_READ_ATTRIBUTES,0));file_id=info(snapshot.h,false);snapshot.close();file.h=opened(copy,GENERIC_READ|(n?DELETE:0),(c.file_doc?FILE_FLAG_DELETE_ON_CLOSE:0),&security.attributes);admitted=bool(file);if(admitted&&c.file_ex)admitted=arm(file.h,copy);}
            if(admitted&&!dir){dir.h=opened(directory,FILE_LIST_DIRECTORY|(c.directory_mode?DELETE:0),FILE_FLAG_BACKUP_SEMANTICS|(c.directory_mode?FILE_FLAG_DELETE_ON_CLOSE:0),&security.attributes);admitted=bool(dir);if(admitted&&c.directory_mode==2)admitted=arm(dir.h,directory);}
            if(admitted)launched=launch(copy,temporary,id,file,dir);
            if(n==0)need(admitted&&launched,"baseline launch must work");
        }catch(const std::exception&e){std::cout<<"{\"case\":"<<n<<",\"operation\":\"CaseFailure\",\"message\":"<<json(std::wstring(e.what(),e.what()+std::char_traits<char>::length(e.what())))<<"}\n";all=false;}
        file.close();dir.close();const int file_after=exists(copy,launched?"AfterChildExit.file":"AfterUnlaunchedHandleRelease.file"),dir_after=exists(directory,launched?"AfterChildExit.directory":"AfterUnlaunchedHandleRelease.directory");
        std::cout<<"{\"case\":"<<n<<",\"operation\":\"MechanismResult\",\"armed\":"<<(admitted?"true":"false")<<",\"launched\":"<<(launched?"true":"false")<<",\"automatic_file_absent\":"<<(launched&&file_after==0?"true":"false")<<",\"automatic_directory_absent\":"<<(launched&&dir_after==0?"true":"false")<<"}\n";
        if(copied)all=clean(copy,file_id,false)&&all;else if(file_after!=0){log("UnexpectedPartialCopyPreserved",false,ERROR_INVALID_DATA,0,copy);all=false;}
        all=clean(directory,dir_id,true)&&all;all=exists(copy,"Final.file")==0&&exists(directory,"Final.directory")==0&&all;
    }
    case_id=-1;root_guard.close();all=clean(root,root_id,true)&&all;all=exists(root,"Final.root")==0&&!handle_close_failed&&all;std::cout<<"{\"status\":\""<<(all?"COMPLETE":"FAIL")<<"\",\"cases\":6,\"mechanisms_assumed_supported\":false,\"owned_sandbox_clean\":"<<(all?"true":"false")<<"}\n";return all?0:1;
}
}
int wmain(int argc,wchar_t**argv){try{if(argc==1)return parent();if(argc==8&&std::wstring_view(argv[1])==L"--child")return child(argc,argv);throw std::runtime_error("parent takes no arguments; child mode requires exact inherited handles and owned self-copy identity");}catch(const std::exception&e){std::cerr<<"Cleanup semantics probe FAILED: "<<e.what()<<'\n';return 2;}}
