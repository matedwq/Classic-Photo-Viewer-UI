#include "build_architecture.hpp"
#include "install_cleanup.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <sddl.h>
#include <shlobj.h>
#include "install_payload.hpp"
#include "install_state.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include <utility>

namespace cpv::install {
namespace {
namespace fs=std::filesystem;
constexpr DWORD cleanup_wait_ms=60000;
[[noreturn]] void failure(const char* message,DWORD error=0){throw std::runtime_error(std::string(message)+(error?" (Windows error "+std::to_string(error)+")":""));}
void trace(const char* stage,DWORD error=0,const char* detail="") noexcept {std::fprintf(stderr,"VIEWER_CLEANUP stage=%s win32=%lu detail=%.512s\n",stage,static_cast<unsigned long>(error),detail);std::fflush(stderr);}
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;
    Handle()=default;explicit Handle(HANDLE value):h(value){}
    ~Handle(){reset();}Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    Handle(Handle&& other) noexcept:h(std::exchange(other.h,INVALID_HANDLE_VALUE)){}
    Handle& operator=(Handle&& other) noexcept {if(this!=&other){reset();h=std::exchange(other.h,INVALID_HANDLE_VALUE);}return *this;}
    explicit operator bool() const noexcept{return h&&h!=INVALID_HANDLE_VALUE;}
    void reset() noexcept {if(*this)CloseHandle(h);h=INVALID_HANDLE_VALUE;}
};
std::uint64_t ticks(FILETIME value){return (std::uint64_t(value.dwHighDateTime)<<32)|value.dwLowDateTime;}
std::wstring wide(std::string_view value){return {value.begin(),value.end()};}
std::wstring spelling(const fs::path& path){
    auto value=path.native();if(value.size()==2&&value[1]==L':')value+=L'\\';if(value.size()>3&&value.back()==L'\\')value.pop_back();
    std::wstring expanded(32768,L'\0');const auto n=GetLongPathNameW(value.c_str(),expanded.data(),static_cast<DWORD>(expanded.size()));
    if(n&&n<expanded.size()){expanded.resize(n);value=std::move(expanded);}if(value.size()>3&&value.back()==L'\\')value.pop_back();return value;
}
bool equal_path(const fs::path& a,const fs::path& b){const auto x=spelling(a),y=spelling(b);return CompareStringOrdinal(x.c_str(),static_cast<int>(x.size()),y.c_str(),static_cast<int>(y.size()),TRUE)==CSTR_EQUAL;}
fs::path final_path(HANDLE file){
    std::wstring value(32768,L'\0');const auto n=GetFinalPathNameByHandleW(file,value.data(),static_cast<DWORD>(value.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    if(!n||n>=value.size())failure("Cannot resolve cleanup object",GetLastError());value.resize(n);
    if(!value.starts_with(L"\\\\?\\")||value.starts_with(L"\\\\?\\UNC\\"))failure("Cleanup requires local disk storage");return fs::path(value.substr(4));
}
BY_HANDLE_FILE_INFORMATION identity(HANDLE file,bool directory){
    BY_HANDLE_FILE_INFORMATION info{};
    if(GetFileType(file)!=FILE_TYPE_DISK||!GetFileInformationByHandle(file,&info))failure("Cannot identify cleanup object",GetLastError());
    if((info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=directory||(!directory&&info.nNumberOfLinks!=1))failure("Cleanup object is linked or not regular");return info;
}
bool same(const BY_HANDLE_FILE_INFORMATION& a,const BY_HANDLE_FILE_INFORMATION& b){return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&a.nFileIndexLow==b.nFileIndexLow;}
struct Directories {
    std::vector<Handle> held;
    explicit Directories(const fs::path& path){
        const auto text=path.native();if(text.size()<4||text.size()>240||text[1]!=L':'||text[2]!=L'\\')failure("Cleanup path is outside local storage bounds");
        fs::path current=path.root_path();
        auto hold=[&](const fs::path& item){
            Handle h(CreateFileW(item.c_str(),FILE_READ_ATTRIBUTES|READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
            if(!h)failure("Cannot hold cleanup directory",GetLastError());(void)identity(h.h,true);if(!equal_path(final_path(h.h),item))failure("Cleanup directory alias changed");held.push_back(std::move(h));
        };
        hold(current);for(const auto& part:path.relative_path()){if(!safe_leaf(part.native()))failure("Unsafe cleanup directory component");current/=part;hold(current);}
    }
};
std::vector<std::uint8_t> user_sid(){
    Handle token;HANDLE raw=nullptr;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))failure("Cannot inspect cleanup account",GetLastError());token=Handle(raw);
    DWORD size=0;GetTokenInformation(token.h,TokenUser,nullptr,0,&size);if(!size||size>16384)failure("Invalid cleanup account token");std::vector<std::uint8_t> data(size);
    if(!GetTokenInformation(token.h,TokenUser,data.data(),size,&size))failure("Cannot read cleanup account",GetLastError());const auto sid=reinterpret_cast<TOKEN_USER*>(data.data())->User.Sid;
    std::vector<std::uint8_t> result(GetLengthSid(sid));if(!CopySid(static_cast<DWORD>(result.size()),result.data(),sid))failure("Cannot retain cleanup account",GetLastError());return result;
}
void private_object(HANDLE object,SE_OBJECT_TYPE kind,DWORD rights){
    const auto user=user_sid();std::array<std::uint8_t,SECURITY_MAX_SID_SIZE> system{};DWORD system_size=static_cast<DWORD>(system.size());
    if(!CreateWellKnownSid(WinLocalSystemSid,nullptr,system.data(),&system_size))failure("Cannot identify cleanup system account",GetLastError());
    PSECURITY_DESCRIPTOR descriptor=nullptr;PSID owner=nullptr;PACL dacl=nullptr;
    const auto status=GetSecurityInfo(object,kind,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&owner,nullptr,&dacl,nullptr,&descriptor);
    if(status!=ERROR_SUCCESS)failure("Cannot inspect cleanup object security",status);
    struct Free {PSECURITY_DESCRIPTOR value;~Free(){LocalFree(value);}} free{descriptor};SECURITY_DESCRIPTOR_CONTROL control{};DWORD revision=0;
    if(!owner||!EqualSid(owner,const_cast<std::uint8_t*>(user.data()))||!GetSecurityDescriptorControl(descriptor,&control,&revision)||!(control&SE_DACL_PROTECTED)||!dacl||dacl->AceCount!=2)failure("Cleanup object is not private to this account");
    bool seen_user=false,seen_system=false;
    for(DWORD i=0;i<dacl->AceCount;++i){void* raw=nullptr;if(!GetAce(dacl,i,&raw))failure("Invalid cleanup ACL");const auto* ace=static_cast<ACCESS_ALLOWED_ACE*>(raw);
        if(ace->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE||(ace->Mask&rights)!=rights)failure("Unexpected cleanup access rule");const auto sid=const_cast<DWORD*>(&ace->SidStart);
        if(EqualSid(sid,const_cast<std::uint8_t*>(user.data()))){if(seen_user)failure("Duplicate cleanup owner");seen_user=true;}
        else if(EqualSid(sid,system.data())){if(seen_system)failure("Duplicate cleanup system account");seen_system=true;}else failure("Cleanup permits an unrelated account");
    }
    if(!seen_user||!seen_system)failure("Incomplete cleanup access rules");
}
struct Security {
    PSECURITY_DESCRIPTOR descriptor{};SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES),nullptr,FALSE};
    Security(){
        const auto user=user_sid();LPWSTR text=nullptr;if(!ConvertSidToStringSidW(const_cast<std::uint8_t*>(user.data()),&text))failure("Cannot format cleanup account",GetLastError());
        // Explicit EVENT_ALL_ACCESS avoids leaving generic ACE masks for the
        // receiver to interpret when it verifies this kernel-object DACL.
        const std::wstring sid(text);LocalFree(text);const auto sddl=L"O:"+sid+L"D:P(A;;0x001f0003;;;SY)(A;;0x001f0003;;;"+sid+L")";
        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&descriptor,nullptr))failure("Cannot protect cleanup events",GetLastError());attributes.lpSecurityDescriptor=descriptor;
    }
    ~Security(){if(descriptor)LocalFree(descriptor);}
};
std::wstring event_name(){std::array<std::uint8_t,16> bytes{};if(BCryptGenRandom(nullptr,bytes.data(),static_cast<ULONG>(bytes.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)failure("Cannot allocate cleanup event identity");std::wstring result(ready_event_prefix);for(auto b:bytes){result+=L"0123456789abcdef"[b>>4];result+=L"0123456789abcdef"[b&15];}return result;}
// Process exit can precede release of the image section or another
// reader. Retry only transient sharing errors and still verify the original
// file IDs, ACL, marker and digest before permitting either deletion.
bool retry_cleanup(DWORD error,unsigned attempt){
    if(attempt>=20||(error!=ERROR_SHARING_VIOLATION&&error!=ERROR_LOCK_VIOLATION&&error!=ERROR_ACCESS_DENIED))return false;
    Sleep(50);return true;
}
Handle open_file(const fs::path& path,bool deletion=false){
    for(unsigned attempt=0;;++attempt){
        Handle file(CreateFileW(path.c_str(),GENERIC_READ|(deletion?DELETE:0),FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(file){
            if(!equal_path(final_path(file.h),path))failure("Cleanup file resolves to another path");
            (void)identity(file.h,false);return file;
        }
        const auto error=GetLastError();
        if(!deletion||!retry_cleanup(error,attempt))failure("Cannot open exact cleanup file",error);
    }
}
void dispose_verified(Handle& file,const char* message){
    FILE_DISPOSITION_INFO remove{TRUE};
    for(unsigned attempt=0;;++attempt){
        if(SetFileInformationByHandle(file.h,FileDispositionInfo,&remove,sizeof(remove))){file.reset();return;}
        const auto error=GetLastError();
        if(!retry_cleanup(error,attempt))failure(message,error);
    }
}
void require_absent(const fs::path& path){
    // Disposition is asynchronous while another reader holds a shared
    // handle. Only observe the name here. Never delete by path on retry.
    for(unsigned attempt=0;;++attempt){
        if(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES){
            const auto error=GetLastError();
            if(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND)return;
            if(!retry_cleanup(error,attempt))failure("Cannot confirm cleanup object absence",error);
        }else{
            if(attempt>=20)failure("Cleanup object remained after disposal");
            Sleep(50);
        }
    }
}
std::vector<std::uint8_t> read(HANDLE file,const fs::path& path,std::size_t limit){
    const auto before=identity(file,false);LARGE_INTEGER length{},zero{};
    if(!equal_path(final_path(file),path)||!GetFileSizeEx(file,&length)||length.QuadPart<0||std::uint64_t(length.QuadPart)>limit||!SetFilePointerEx(file,zero,nullptr,FILE_BEGIN))failure("Unsafe cleanup file size or identity",GetLastError());
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length.QuadPart));for(std::size_t at=0;at<bytes.size();){const auto count=static_cast<DWORD>(std::min<std::size_t>(bytes.size()-at,1024u*1024u));DWORD got=0;
        if(!ReadFile(file,bytes.data()+at,count,&got,nullptr)||got!=count)failure("Cannot read exact cleanup file",GetLastError());at+=got;}
    const auto after=identity(file,false);if(!same(before,after)||before.nFileSizeHigh!=after.nFileSizeHigh||before.nFileSizeLow!=after.nFileSizeLow||ticks(before.ftLastWriteTime)!=ticks(after.ftLastWriteTime))failure("Cleanup file changed during validation");return bytes;
}
fs::path local_directory(const ViewerCleanupRequest& request){
    (void)staging_marker(request.staging_token,request.setup_sha256);PWSTR local=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))||!local)failure("Cannot locate cleanup storage");fs::path root(local);CoTaskMemFree(local);return root/(std::wstring(update_staging_prefix)+wide(request.staging_token));
}
fs::path own_module(){std::wstring path(32768,L'\0');const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));if(!n||n>=path.size())failure("Cannot identify cleanup viewer",GetLastError());path.resize(n);return fs::path(path);}
struct Proof {
    fs::path directory,setup,marker;
    Directories directories;
    Handle process,setup_file,marker_file,ready,committed;
    BY_HANDLE_FILE_INFORMATION setup_id{},marker_id{},directory_id{};
    explicit Proof(const ViewerCleanupRequest& request):directory(local_directory(request)),setup(directory/fs::path(setup_filename)),marker(directory/fs::path(update_staging_marker)),directories(directory){
        if(request.setup_pid==GetCurrentProcessId())failure("Cleanup parent cannot be this viewer");
        directory_id=identity(directories.held.back().h,true);private_object(directories.held.back().h,SE_FILE_OBJECT,FILE_ALL_ACCESS);
        process=Handle(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,request.setup_pid));if(!process)failure("Cannot bind cleanup parent",GetLastError());
        FILETIME created{},ended{},kernel{},user{};if(!GetProcessTimes(process.h,&created,&ended,&kernel,&user)||ticks(created)!=request.setup_created||WaitForSingleObject(process.h,0)!=WAIT_TIMEOUT)failure("Cleanup parent identity or lifetime differs");
        std::wstring path(32768,L'\0');DWORD count=static_cast<DWORD>(path.size());if(!QueryFullProcessImageNameW(process.h,0,path.data(),&count))failure("Cannot identify cleanup parent image",GetLastError());path.resize(count);
        if(!equal_path(fs::path(path),setup))failure("Cleanup parent is not the exact staged Setup");
        setup_file=open_file(setup);marker_file=open_file(marker);setup_id=identity(setup_file.h,false);marker_id=identity(marker_file.h,false);
        const auto setup_bytes=read(setup_file.h,setup,payload_limit);if(sha256(setup_bytes)!=request.setup_sha256)failure("Cleanup Setup hash differs");const auto pe=inspect_pe(setup_bytes);
        const auto self=own_module();Directories viewer_directories(self.parent_path());auto viewer_file=open_file(self);const auto viewer=inspect_pe(read(viewer_file.h,self,payload_limit));
        if(pe.original_filename!=setup_filename||pe.product_name!=L"Classic Photo Viewer UI"||pe.company_name!=L"matedwq"||pe.machine!=cpv::pe_machine||pe.subsystem!=2||pe.is_dll||pe.file_version!=pe.product_version||
            viewer.original_filename!=viewer_filename||viewer.product_name!=pe.product_name||viewer.company_name!=pe.company_name||viewer.machine!=cpv::pe_machine||viewer.subsystem!=2||viewer.is_dll||viewer.file_version!=pe.file_version||viewer.product_version!=pe.product_version)failure("Cleanup Setup/viewer product identities differ");
        const auto data=read(marker_file.h,marker,1024);if(std::string(data.begin(),data.end())!=staging_marker(request.staging_token,request.setup_sha256))failure("Cleanup marker differs");
        ready=Handle(OpenEventW(EVENT_MODIFY_STATE|READ_CONTROL,FALSE,request.ready_event.c_str()));committed=Handle(OpenEventW(SYNCHRONIZE|READ_CONTROL,FALSE,request.committed_event.c_str()));
        if(!ready||!committed)failure("Cannot open private cleanup handshake",GetLastError());
        private_object(ready.h,SE_KERNEL_OBJECT,EVENT_ALL_ACCESS);private_object(committed.h,SE_KERNEL_OBJECT,EVENT_ALL_ACCESS);
    }
};
DWORD remaining(ULONGLONG deadline){const auto now=GetTickCount64();if(now>=deadline)failure("Cleanup handshake exceeded its bounded wait");return static_cast<DWORD>(deadline-now);}
void run_cleanup(const ViewerCleanupRequest& request) noexcept {
    const char* stage="validate";
    try{
        (void)viewer_cleanup_arguments(request);const auto deadline=GetTickCount64()+cleanup_wait_ms;Proof proof(request);
        if(WaitForSingleObject(proof.process.h,0)!=WAIT_TIMEOUT)failure("Setup exited before cleanup readiness");
        stage="ready";if(!SetEvent(proof.ready.h))failure("Cannot acknowledge cleanup readiness",GetLastError());
        stage="wait_committed";HANDLE waits[]{proof.committed.h,proof.process.h};const auto first=WaitForMultipleObjects(2,waits,FALSE,remaining(deadline));
        if(first!=WAIT_OBJECT_0&&first!=WAIT_OBJECT_0+1)failure("Cleanup commit wait failed",first==WAIT_FAILED?GetLastError():ERROR_TIMEOUT);
        if(WaitForSingleObject(proof.committed.h,0)!=WAIT_OBJECT_0)failure("Setup exited without committing cleanup");
        stage="wait_setup_exit";const auto ended=WaitForSingleObject(proof.process.h,remaining(deadline));if(ended!=WAIT_OBJECT_0)failure("Setup did not exit within cleanup bound",ended==WAIT_FAILED?GetLastError():ERROR_TIMEOUT);
        DWORD exit=STILL_ACTIVE;if(!GetExitCodeProcess(proof.process.h,&exit)||exit!=0)failure("Setup did not complete successfully");proof.process.reset();
        stage="revalidate_after_exit";proof.setup_file.reset();proof.marker_file.reset();auto setup=open_file(proof.setup,true),marker=open_file(proof.marker,true);
        if(!same(identity(setup.h,false),proof.setup_id)||!same(identity(marker.h,false),proof.marker_id)||!same(identity(proof.directories.held.back().h,true),proof.directory_id))failure("Cleanup objects were replaced after Setup exit");
        private_object(proof.directories.held.back().h,SE_FILE_OBJECT,FILE_ALL_ACCESS);
        if(sha256(read(setup.h,proof.setup,payload_limit))!=request.setup_sha256)failure("Setup changed before final deletion");const auto marker_bytes=read(marker.h,proof.marker,1024);
        if(std::string(marker_bytes.begin(),marker_bytes.end())!=staging_marker(request.staging_token,request.setup_sha256))failure("Marker changed before final deletion");
        stage="delete_setup";dispose_verified(setup,"Cannot remove exited Setup");
        stage="delete_marker";dispose_verified(marker,"Cannot remove exact cleanup marker");
        stage="confirm_file_removal";require_absent(proof.setup);require_absent(proof.marker);
        stage="delete_empty_directory";proof.directories.held.pop_back();
        // A scanner can still have an open directory handle after both
        // verified files disappear. Retry sharing conflicts for at most
        // one second per operation. Never remove a replacement or an unrelated entry.
        Handle directory;
        for(unsigned attempt=0;;++attempt){
            directory=Handle(CreateFileW(proof.directory.c_str(),FILE_READ_ATTRIBUTES|READ_CONTROL|DELETE,
                FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
            if(directory)break;
            const auto error=GetLastError();
            if(!retry_cleanup(error,attempt))failure("Cannot bind empty cleanup directory",error);
        }
        if(!same(identity(directory.h,true),proof.directory_id)||!equal_path(final_path(directory.h),proof.directory))
            failure("Cleanup directory changed before removal");
        private_object(directory.h,SE_FILE_OBJECT,FILE_ALL_ACCESS);
        FILE_DISPOSITION_INFO remove{TRUE};
        for(unsigned attempt=0;;++attempt){
            if(SetFileInformationByHandle(directory.h,FileDispositionInfo,&remove,sizeof(remove)))break;
            const auto error=GetLastError();
            if(error==ERROR_DIR_NOT_EMPTY){
                // An entry can remain pending deletion for a short time.
                // Retry only on the verified directory handle, never its contents.
                if(attempt<20){Sleep(50);continue;}
                trace("unrelated_entries_preserved",error);return;
            }
            if(!retry_cleanup(error,attempt))failure("Cannot remove empty cleanup directory",error);
        }
        directory.reset();require_absent(proof.directory);trace("complete");
    }catch(const std::exception& error){trace(stage,ERROR_INVALID_DATA,error.what());}
    catch(...){trace(stage,ERROR_INVALID_DATA,"Unexpected cleanup failure");}
}
}
struct ViewerCleanupSession::Impl {
    std::thread worker;
    explicit Impl(ViewerCleanupRequest request):worker([request=std::move(request)]{run_cleanup(request);}){}
    ~Impl(){if(worker.joinable())worker.join();}
};
ViewerCleanupSession::ViewerCleanupSession(ViewerCleanupRequest request):impl_(std::make_unique<Impl>(std::move(request))){}
ViewerCleanupSession::~ViewerCleanupSession()=default;
std::unique_ptr<ViewerCleanupSession> begin_viewer_cleanup(const ViewerCleanupRequest& request){(void)viewer_cleanup_arguments(request);return std::make_unique<ViewerCleanupSession>(request);}

struct UpdateCleanupHandoff::Impl {
    ViewerCleanupRequest request;
    Handle ready,committed;
    explicit Impl(const Request& update){
        if(update.action!=Action::apply_update)failure("Cleanup handoff is only valid after an update");
        request.setup_pid=GetCurrentProcessId();FILETIME created{},ended{},kernel{},user{};
        if(!GetProcessTimes(GetCurrentProcess(),&created,&ended,&kernel,&user))failure("Cannot bind Setup cleanup process",GetLastError());request.setup_created=ticks(created);
        request.setup_sha256=update.setup_sha256;request.staging_token=update.staging_token;request.ready_event=event_name();request.committed_event=event_name();Security security;
        ready=Handle(CreateEventW(&security.attributes,TRUE,FALSE,request.ready_event.c_str()));if(!ready||GetLastError()==ERROR_ALREADY_EXISTS)failure("Cannot allocate private cleanup readiness event",GetLastError());
        committed=Handle(CreateEventW(&security.attributes,TRUE,FALSE,request.committed_event.c_str()));if(!committed||GetLastError()==ERROR_ALREADY_EXISTS)failure("Cannot allocate private cleanup commit event",GetLastError());
        (void)viewer_cleanup_arguments(request);
    }
};
UpdateCleanupHandoff::UpdateCleanupHandoff(const Request& update):impl_(std::make_unique<Impl>(update)){}
UpdateCleanupHandoff::~UpdateCleanupHandoff()=default;
std::vector<std::wstring> UpdateCleanupHandoff::arguments(const std::wstring& photo) const {auto request=impl_->request;request.reopen=photo;return viewer_cleanup_arguments(request);}
bool UpdateCleanupHandoff::ready() const noexcept {return WaitForSingleObject(impl_->ready.h,0)==WAIT_OBJECT_0;}
bool UpdateCleanupHandoff::commit() noexcept {const bool ok=SetEvent(impl_->committed.h)!=FALSE;trace(ok?"handoff_committed":"handoff_commit_failed",ok?0:GetLastError());return ok;}
}
#endif
