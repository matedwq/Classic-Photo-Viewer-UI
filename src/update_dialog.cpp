#include "dialog_style.hpp"
#include "update_dialog.hpp"
#include "update_network.hpp"
#include "install_payload.hpp"
#include "install_protocol.hpp"
#include "file_checksums.hpp"
#include "version.hpp"
#if defined(CPV_UPDATE_TESTING)
#include "update_test.hpp"
#include <mutex>
#endif
#include <bcrypt.h>
#include <commctrl.h>
#include <sddl.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace cpv {
namespace update_detail {
using namespace update;
namespace fs=std::filesystem;
constexpr int Name=2201,VersionLabel=2202,Url=2203,Copyright=2204,
    Check=2205,Status=2206,NewVersion=2207,Indicator=2208,Action=2209,Copy=2211;
constexpr UINT_PTR timer_id=71;
// At most one native worker, including cancellation cleanup, can survive a
// dialog close. A reopened dialog can never accumulate background requests.
std::atomic_bool worker_busy=false;
#if defined(CPV_UPDATE_TESTING)
std::mutex cleanup_trace_mutex;
update::test::CleanupTrace cleanup_trace;
std::atomic_bool cleanup_trace_overflow=false;
void trace_cleanup(const char* operation,const fs::path& path,HANDLE handle,bool success,DWORD error,unsigned flags=0,const void* object=nullptr,long owners=0) noexcept {
    const DWORD saved=GetLastError();
    try{
        const std::lock_guard lock(cleanup_trace_mutex);
        if(cleanup_trace.events.size()<128)cleanup_trace.events.push_back({operation,path.native(),reinterpret_cast<std::uintptr_t>(handle),error,flags,success,reinterpret_cast<std::uintptr_t>(object),owners});
        else cleanup_trace_overflow.store(true);
    }catch(...){cleanup_trace_overflow.store(true);}
    SetLastError(saved);
}
#endif
[[noreturn]] void win_error(const char* text){throw std::runtime_error(std::string(text)+" (Windows error "+std::to_string(GetLastError())+").");}
void checkpoint(std::stop_token stop){if(stop.stop_requested())throw Cancelled{};}
std::wstring widen(std::string_view value){return {value.begin(),value.end()};}
std::string narrow_version(){const std::wstring_view value(version_text);return {value.begin(),value.end()};}
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    Handle()=default;
    explicit Handle(HANDLE handle):value(handle){}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    Handle(Handle&& other) noexcept:value(std::exchange(other.value,INVALID_HANDLE_VALUE)){}
    Handle& operator=(Handle&& other) noexcept{if(this!=&other){reset();value=std::exchange(other.value,INVALID_HANDLE_VALUE);}return *this;}
    ~Handle(){reset();}
    explicit operator bool() const noexcept{return value&&value!=INVALID_HANDLE_VALUE;}
#if defined(CPV_UPDATE_TESTING)
    void reset(HANDLE next=INVALID_HANDLE_VALUE) noexcept{
        if(*this){
            const bool closed=CloseHandle(value)!=FALSE;const DWORD error=closed?ERROR_SUCCESS:GetLastError();
            trace_cleanup("CloseHandle",{},value,closed,error);
        }
        value=next;
    }
#else
    void reset(HANDLE next=INVALID_HANDLE_VALUE) noexcept{if(*this)CloseHandle(value);value=next;}
#endif
};
struct Mapping {
    Handle mapping;
    const std::uint8_t* bytes{};
    std::size_t size{};
    explicit Mapping(HANDLE file){
        LARGE_INTEGER length{};if(!GetFileSizeEx(file,&length)||length.QuadPart<512||static_cast<std::uint64_t>(length.QuadPart)>max_setup_bytes)throw std::runtime_error("Downloaded Setup has an invalid size.");
        size=static_cast<std::size_t>(length.QuadPart);mapping.reset(CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr));if(!mapping)win_error("Unable to map downloaded Setup");
        bytes=static_cast<const std::uint8_t*>(MapViewOfFile(mapping.value,FILE_MAP_READ,0,0,0));if(!bytes)win_error("Unable to read downloaded Setup");
    }
    ~Mapping(){if(bytes)UnmapViewOfFile(bytes);}
    std::span<const std::uint8_t> span() const{return {bytes,size};}
};
struct PrivateSecurity {
    PSECURITY_DESCRIPTOR descriptor{};
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES),nullptr,FALSE};
    PrivateSecurity(){
        Handle token;HANDLE raw{};if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))win_error("Unable to inspect update owner");token.reset(raw);
        DWORD size=0;GetTokenInformation(token.value,TokenUser,nullptr,0,&size);if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER||size==0||size>16384)win_error("Unable to inspect update owner SID");
        std::vector<std::uint8_t> buffer(size);if(!GetTokenInformation(token.value,TokenUser,buffer.data(),size,&size))win_error("Unable to read update owner SID");
        LPWSTR sid=nullptr;if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid,&sid))win_error("Unable to format update owner SID");
        const std::wstring owner(sid);LocalFree(sid);
        const std::wstring text=L"O:"+owner+L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;"+owner+L")";
        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(text.c_str(),SDDL_REVISION_1,&descriptor,nullptr))win_error("Unable to protect update staging");
        attributes.lpSecurityDescriptor=descriptor;
    }
    ~PrivateSecurity(){if(descriptor)LocalFree(descriptor);}
};
std::wstring random_suffix(){
    std::array<unsigned char,16> bytes{};if(BCryptGenRandom(nullptr,bytes.data(),static_cast<ULONG>(bytes.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)throw std::runtime_error("Unable to create a private update identifier.");
    constexpr wchar_t hex[]=L"0123456789abcdef";std::wstring result;result.reserve(32);for(auto byte:bytes){result+=hex[byte>>4];result+=hex[byte&15];}return result;
}
struct VerifiedSetup {
    fs::path directory,path,marker;
    std::wstring token;
    Handle directory_lock,file,marker_file;
    Release release;
    bool file_created{},marker_created{};
    std::atomic_bool handed_off=false;
#if defined(CPV_UPDATE_TESTING)
    VerifiedSetup(){trace_cleanup("VerifiedSetup.construct",{},nullptr,true,ERROR_SUCCESS,0,this);}
#endif
    ~VerifiedSetup(){
#if defined(CPV_UPDATE_TESTING)
        const unsigned flags=(file_created?1u:0u)|(marker_created?2u:0u)|(handed_off.load()?4u:0u);
        trace_cleanup("VerifiedSetup.begin",directory,nullptr,true,ERROR_SUCCESS,flags,this);
#endif
        file.reset();marker_file.reset();directory_lock.reset();
        if(!handed_off.load()){
#if defined(CPV_UPDATE_TESTING)
            if(file_created){const bool removed=DeleteFileW(path.c_str())!=FALSE;const DWORD error=removed?ERROR_SUCCESS:GetLastError();trace_cleanup("DeleteFile.Setup",path,nullptr,removed,error,flags);}
            if(marker_created){const bool removed=DeleteFileW(marker.c_str())!=FALSE;const DWORD error=removed?ERROR_SUCCESS:GetLastError();trace_cleanup("DeleteFile.marker",marker,nullptr,removed,error,flags);}
            if(!directory.empty()){const bool removed=RemoveDirectoryW(directory.c_str())!=FALSE;const DWORD error=removed?ERROR_SUCCESS:GetLastError();trace_cleanup("RemoveDirectory",directory,nullptr,removed,error,flags);}
#else
            if(file_created)DeleteFileW(path.c_str());
            if(marker_created)DeleteFileW(marker.c_str());
            if(!directory.empty())RemoveDirectoryW(directory.c_str());
#endif
        }
    }
};
void validate_setup(HANDLE file,const Release& release,std::stop_token stop){
    checkpoint(stop);BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(file,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))throw std::runtime_error("Downloaded Setup is not a regular file.");
    Mapping mapping(file);if(mapping.size!=release.bytes)throw std::runtime_error("Downloaded Setup size does not match the release.");
    ChecksumStream hash;for(std::size_t at=0;at<mapping.size;){checkpoint(stop);const auto size=std::min<std::size_t>(256u*1024u,mapping.size-at);hash.update(mapping.span().subspan(at,size));at+=size;}
    if(hash.digest().sha256!=release.sha256)throw std::runtime_error("Downloaded Setup SHA256 does not match the release.");
    checkpoint(stop);const auto pe=install::inspect_pe(mapping.span());
    if(pe.machine!=0x8664||pe.subsystem!=2||pe.is_dll||pe.file_version!=release.version.components||pe.product_version!=release.version.components||
        pe.original_filename!=install::setup_filename||pe.product_name!=L"Classic Photo Viewer UI"||pe.company_name!=L"matedwq")throw std::runtime_error("Downloaded Setup architecture, version or product identity is invalid.");
}
void download_setup(VerifiedSetup& result,Transport& transport,const Release& release,
    std::stop_token stop,const TransferProgress& progress){
    checkpoint(stop);wchar_t local[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))throw std::runtime_error("Unable to locate private update storage.");
    PrivateSecurity security;result.release=release;
    for(unsigned attempt=0;attempt<4;++attempt){
        auto token=random_suffix();auto directory=fs::path(local)/(std::wstring(install::update_staging_prefix)+token);
        if(CreateDirectoryW(directory.c_str(),&security.attributes)){result.directory=std::move(directory);result.token=std::move(token);break;}
        if(GetLastError()!=ERROR_ALREADY_EXISTS)win_error("Unable to create private update storage");
    }
    if(result.directory.empty())throw std::runtime_error("Unable to allocate private update storage.");
    result.directory_lock.reset(CreateFileW(result.directory.c_str(),FILE_LIST_DIRECTORY|READ_CONTROL,
        FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!result.directory_lock)win_error("Unable to protect update directory identity");
    BY_HANDLE_FILE_INFORMATION directory_info{};
    if(!GetFileInformationByHandle(result.directory_lock.value,&directory_info)||(directory_info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))throw std::runtime_error("Update storage is a reparse point.");
    result.path=result.directory/std::wstring(install::setup_filename);
    Handle output(CreateFileW(result.path.c_str(),GENERIC_WRITE|GENERIC_READ,FILE_SHARE_READ,
        &security.attributes,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!output)win_error("Unable to create the update download");
    result.file_created=true;
#if defined(CPV_UPDATE_TESTING)
    trace_cleanup("CreateFile.Setup",result.path,output.value,true,ERROR_SUCCESS,1,&result);
#endif
    transfer(transport,release.url,RequestKind::asset,max_setup_bytes,release.bytes,stop,
        [&](std::span<const std::uint8_t> bytes){DWORD written=0;if(!WriteFile(output.value,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)||written!=bytes.size())win_error("Unable to write the update download");},progress);
    checkpoint(stop);if(!FlushFileBuffers(output.value))win_error("Unable to finish the update download");output.reset();
    // Re-open without write/delete sharing and verify this exact handle. It
    // remains locked through the eventual CreateProcess/readiness handshake.
    result.file.reset(CreateFileW(result.path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!result.file)win_error("Unable to lock the verified update");
    validate_setup(result.file.value,release,stop);
    const auto marker=install::staging_marker(std::string(result.token.begin(),result.token.end()),release.sha256);
    result.marker=result.directory/std::wstring(install::update_staging_marker);
    Handle marker_output(CreateFileW(result.marker.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&security.attributes,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!marker_output)win_error("Unable to create the exact update staging marker");
    result.marker_created=true;
    DWORD written=0;
    if(!WriteFile(marker_output.value,marker.data(),static_cast<DWORD>(marker.size()),&written,nullptr)||written!=marker.size()||!FlushFileBuffers(marker_output.value))win_error("Unable to finish the update staging marker");
    marker_output.reset();
    result.marker_file.reset(CreateFileW(result.marker.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!result.marker_file)win_error("Unable to lock the exact update staging marker");
}
std::wstring executable_path(){
    std::vector<wchar_t> text(32768);const DWORD count=GetModuleFileNameW(nullptr,text.data(),static_cast<DWORD>(text.size()));
    if(count==0||count>=text.size())win_error("Unable to locate the running viewer");
    return {text.data(),count};
}
std::wstring absolute_photo(const std::wstring& image){
    if(image.empty())return {};
    const DWORD needed=GetFullPathNameW(image.c_str(),0,nullptr,nullptr);if(needed==0||needed>32768)win_error("Unable to preserve the current photo path");
    std::vector<wchar_t> path(needed);const DWORD count=GetFullPathNameW(image.c_str(),needed,path.data(),nullptr);if(count==0||count>=needed)win_error("Unable to preserve the current photo path");return {path.data(),count};
}
std::uint64_t filetime(FILETIME value){return (static_cast<std::uint64_t>(value.dwHighDateTime)<<32)|value.dwLowDateTime;}
struct Launch {
    Handle process,ready,proceed;
};
struct Job {
    Operation operation{};
    std::uint64_t generation{};
    std::stop_source stop;
    std::atomic_bool done=false,ready=false,committed=false;
    std::atomic<std::uint64_t> bytes=0;
    std::optional<Release> release;
    std::shared_ptr<VerifiedSetup> setup;
    std::shared_ptr<Launch> launch;
    std::string error;
};
void run_installer(Job& job,const std::wstring& image){
    const auto stop=job.stop.get_token();checkpoint(stop);auto setup=job.setup;
    if(!setup)throw std::runtime_error("No verified Setup is ready.");
    validate_setup(setup->file.value,setup->release,stop);
    const auto target=executable_path();const auto expected=snapshot_file(target);
    const auto hashes=checksum_file(target,expected,stop);if(hashes.status==ChecksumStatus::cancelled)throw Cancelled{};
    if(hashes.status!=ChecksumStatus::success||!hashes.values)throw std::runtime_error("The running viewer changed before Reload.");
    FILETIME created{},exit{},kernel{},user{};if(!GetProcessTimes(GetCurrentProcess(),&created,&exit,&kernel,&user))win_error("Unable to bind the running viewer process");
    PrivateSecurity security;auto launch=std::make_shared<Launch>();
    const auto ready_name=std::wstring(install::ready_event_prefix)+random_suffix();
    const auto proceed_name=std::wstring(install::ready_event_prefix)+random_suffix();
    launch->ready.reset(CreateEventW(&security.attributes,TRUE,FALSE,ready_name.c_str()));if(!launch->ready||GetLastError()==ERROR_ALREADY_EXISTS)throw std::runtime_error("Unable to allocate the installer readiness event.");
    launch->proceed.reset(CreateEventW(&security.attributes,TRUE,FALSE,proceed_name.c_str()));if(!launch->proceed||GetLastError()==ERROR_ALREADY_EXISTS)throw std::runtime_error("Unable to allocate the installer confirmation event.");
    std::vector<std::wstring> arguments{L"--apply-update",L"--target",target,L"--parent-pid",std::to_wstring(GetCurrentProcessId()),
        L"--parent-created",std::to_wstring(filetime(created)),L"--expected-sha256",widen(hashes.values->sha256),
        L"--ready-event",ready_name,L"--proceed-event",proceed_name,L"--setup-sha256",widen(setup->release.sha256),L"--staging-token",setup->token};
    const auto photo=absolute_photo(image);if(!photo.empty()){arguments.push_back(L"--reopen");arguments.push_back(photo);}
    (void)install::parse_arguments(arguments);
    std::wstring command=install::quote_argument(setup->path.native());for(const auto& argument:arguments){command+=' ';command+=install::quote_argument(argument);}
    if(command.size()>32760)throw std::runtime_error("The update command exceeds the Windows limit.");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};checkpoint(stop);
    if(!CreateProcessW(setup->path.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,setup->directory.c_str(),&startup,&process))win_error("Unable to start the verified installer");
    launch->process.reset(process.hProcess);CloseHandle(process.hThread);
    try{
        const auto deadline=GetTickCount64()+30000;
        HANDLE handles[]{launch->ready.value,launch->process.value};
        for(;;){
            checkpoint(stop);if(GetTickCount64()>=deadline)throw std::runtime_error("Setup did not confirm that Reload is safe.");
            const DWORD wait=WaitForMultipleObjects(2,handles,FALSE,50);
            if(wait==WAIT_OBJECT_0){DWORD code=0;if(!GetExitCodeProcess(launch->process.value,&code)||code!=STILL_ACTIVE)throw std::runtime_error("Setup exited before Reload was confirmed.");break;}
            if(wait==WAIT_OBJECT_0+1)throw std::runtime_error("Setup rejected the update before the viewer closed.");
            if(wait!=WAIT_TIMEOUT)win_error("Unable to wait for Setup readiness");
        }
        job.launch=launch;job.ready.store(true,std::memory_order_release);
        // The UI signals proceed only while this exact Reload remains current.
        // No HWND or borrowed dialog pointer ever crosses into this worker.
        while(!job.committed.load(std::memory_order_acquire)){
            checkpoint(stop);const auto wait=WaitForSingleObject(launch->process.value,20);
            if(wait==WAIT_OBJECT_0)throw std::runtime_error("Setup exited before Reload was confirmed.");
            if(wait!=WAIT_TIMEOUT)win_error("Unable to verify Setup before Reload");
        }
    }catch(...){
        // With proceed unset, the protocol aborts without target changes. Keep
        // the verified file alive until its bounded 30-second wait terminates.
        if(!job.committed.load())WaitForSingleObject(launch->process.value,31000);
        throw;
    }
}
struct Context {
    HWND owner{};
    std::wstring image;
    State state;
    std::shared_ptr<Transport> transport;
    std::shared_ptr<Job> job;
    std::shared_ptr<VerifiedSetup> setup;
    ui::Layout layout;
    unsigned frame{};
    std::wstring message;
    bool failed{};
#if defined(CPV_UPDATE_TESTING)
    std::optional<update::test::Hooks> hooks;
#endif
    ~Context(){if(job)job->stop.request_stop();}
};
void status_position(HWND w,Context& c){
    const bool row=c.state.release().has_value();
    c.layout.place(w,Status,10,row?205:173,row?325:456,row?47:49);
}
bool arrange(HWND w,Context& c,int target=0){
    auto& u=c.layout;
    if(!u.apply(w,Name,54,target))return false;
    u.place(w,VersionLabel,14,33,450,19);
    u.place(w,Url,11,70,418,22);
    u.place(w,Copy,440,71,24,16);
    u.place(w,Copyright,12,99,451,20);
    u.button(w,Check,10,142);
    u.place(w,NewVersion,10,183,284,16);
    u.place(w,Indicator,304,177,28,28);
    u.button(w,Action,u.right,179);
    u.button(w,IDCANCEL,u.right);
    status_position(w,c);
    return true;
}
void paint_state(HWND dlg,Context& c){
    status_position(dlg,c);
    const auto phase=c.state.phase();const bool row=c.state.release().has_value();
    for(const int id:{NewVersion,Indicator,Action})ShowWindow(GetDlgItem(dlg,id),row?SW_SHOW:SW_HIDE);
    EnableWindow(GetDlgItem(dlg,Check),!c.state.busy());
    EnableWindow(GetDlgItem(dlg,NewVersion),TRUE);
    EnableWindow(GetDlgItem(dlg,Action),row&&!c.state.busy());
    const bool reload=phase==Phase::ready||phase==Phase::starting||(phase==Phase::error&&c.state.retry()==Operation::launch);
    SetDlgItemTextW(dlg,Action,reload?L"Reload":L"Download&&Install");
    if(row){const auto text=L"New version: "+widen(c.state.release()->tag);SetDlgItemTextW(dlg,NewVersion,text.c_str());}
    SetDlgItemTextW(dlg,Status,c.message.c_str());
    ShowWindow(GetDlgItem(dlg,Status),c.message.empty()?SW_HIDE:SW_SHOW);
    InvalidateRect(GetDlgItem(dlg,Indicator),nullptr,TRUE);
}
void start(HWND dlg,Context& c,Operation operation){
    const auto generation=c.state.begin(operation);
    if(operation==Operation::check)c.setup.reset();
    auto job=std::make_shared<Job>();job->operation=operation;job->generation=generation;
    if(operation==Operation::download)job->release=c.state.release();
    if(operation==Operation::launch)job->setup=c.setup;
    c.job=job;c.message.clear();
    const auto transport=c.transport;const auto image=c.image;
#if defined(CPV_UPDATE_TESTING)
    const auto fake_launch=c.hooks?c.hooks->launch:std::function<bool(const std::wstring&)>{};
#endif
    if(worker_busy.exchange(true)){c.job.reset();c.state.failed(generation);c.message=L"A cancelled request is finishing. Please try again shortly.";paint_state(dlg,c);return;}
    try{
        std::thread([job,transport,image
#if defined(CPV_UPDATE_TESTING)
            ,fake_launch
#endif
        ]() mutable {
            bool failed=false;
#if defined(CPV_UPDATE_TESTING)
            std::weak_ptr<VerifiedSetup> observed_setup;
#endif
            try{
                if(job->operation==Operation::check)job->release=parse_latest_release(fetch_metadata(*transport,job->stop.get_token()),parse_version(narrow_version()));
                else if(job->operation==Operation::download){
                    // The Job owns partial staging before the first file is
                    // created. A throwing download only borrows that object;
                    // no returned shared_ptr carries its exceptional lifetime.
                    job->setup=std::make_shared<VerifiedSetup>();
#if defined(CPV_UPDATE_TESTING)
                    observed_setup=job->setup;
                    trace_cleanup("Job.setup.created",{},nullptr,true,ERROR_SUCCESS,0,job->setup.get(),job->setup.use_count());
#endif
                    download_setup(*job->setup,*transport,*job->release,job->stop.get_token(),[job](std::uint64_t n){job->bytes.store(n);});
                }
                else {
#if defined(CPV_UPDATE_TESTING)
                    if(fake_launch){
                        if(!fake_launch(image))throw std::runtime_error("Test installer rejected readiness.");
                        job->launch=std::make_shared<Launch>();job->launch->proceed.reset(CreateEventW(nullptr,TRUE,FALSE,nullptr));if(!job->launch->proceed)win_error("Test proceed event");job->ready.store(true,std::memory_order_release);
                        while(!job->committed.load(std::memory_order_acquire)){checkpoint(job->stop.get_token());std::this_thread::sleep_for(std::chrono::milliseconds(5));}
                    }else
#endif
                    run_installer(*job,image);
                }
                if(!job->committed.load())checkpoint(job->stop.get_token());
            }catch(const Cancelled&){failed=true;job->error="Update cancelled.";}
            catch(const std::exception& error){failed=true;job->error=error.what();}
            catch(...){failed=true;job->error="The update could not be completed.";}
            if(failed&&job->error.empty())job->error="The update could not be completed.";
            if(job->operation==Operation::download&&failed){
#if defined(CPV_UPDATE_TESTING)
                const auto identity=job->setup.get();
                trace_cleanup("Job.setup.failed",job->setup?job->setup->directory:fs::path{},nullptr,true,ERROR_SUCCESS,0,identity,job->setup.use_count());
#endif
                // Includes cancellation at the post-download checkpoint. A
                // failed launch deliberately retains its verified retry file.
                job->setup.reset();
#if defined(CPV_UPDATE_TESTING)
                trace_cleanup("Job.setup.failed.released",{},nullptr,observed_setup.expired(),ERROR_SUCCESS,0,identity,observed_setup.use_count());
#endif
            }
            job->done.store(true,std::memory_order_release);
            // Cancellation can leave this capture as the last Job/Setup owner.
            // Release its file locks and private staging before reporting idle.
            job.reset();
            worker_busy.store(false,std::memory_order_release);
        }).detach();
    }catch(...){worker_busy.store(false);c.job.reset();c.state.failed(generation);c.message=L"Unable to start the update worker.";}
    paint_state(dlg,c);
}
void stop(Context& c){if(c.job)c.job->stop.request_stop();c.state.cancel();}
void poll(HWND dlg,Context& c){
    if(c.job){
        const auto job=c.job;
        if(job->operation==Operation::launch&&job->ready.load(std::memory_order_acquire)&&c.state.launch_ready(job->generation)){
            bool installer_alive=job->launch&&job->launch->process&&WaitForSingleObject(job->launch->process.value,0)==WAIT_TIMEOUT;
#if defined(CPV_UPDATE_TESTING)
            if(c.hooks&&c.hooks->launch&&job->launch&&!job->launch->process)installer_alive=true;
#endif
            if(!job->stop.stop_requested()&&installer_alive&&SetEvent(job->launch->proceed.value)){
                if(job->setup){
#if defined(CPV_UPDATE_TESTING)
                    if(!c.hooks)
#endif
                    job->setup->handed_off.store(true);
                }
                job->committed.store(true,std::memory_order_release);
#if defined(CPV_UPDATE_TESTING)
                if(c.hooks&&c.hooks->proceeded)c.hooks->proceeded();
#endif
                EndDialog(dlg,IDOK);PostMessageW(c.owner,WM_CLOSE,0,0);return;
            }
            job->stop.request_stop();c.state.failed(job->generation);c.message=L"Unable to confirm Reload. The running viewer was kept open.";paint_state(dlg,c);
        }
        // Keep the next explicit action disabled until the finished worker has
        // released its ownership. The ready/proceed handshake above must stay
        // independent because that worker intentionally waits for UI approval.
        if(job->done.load(std::memory_order_acquire)&&!worker_busy.load(std::memory_order_acquire)){
            // Consume the completion before any Win32 call can re-enter WM_TIMER.
            // The local shared_ptr keeps its result alive while rendering.
            c.job.reset();
            if(job->generation==c.state.generation()){
                if(!job->error.empty()){c.state.failed(job->generation);c.message=widen(job->error);}
                else if(job->operation==Operation::check){
                    if(c.state.checked(job->generation,job->release))
                        c.message=job->release?L"":L"No updates available.";
                }
                else if(job->operation==Operation::download){c.setup=job->setup;c.state.downloaded(job->generation);c.message.clear();}
            }
            paint_state(dlg,c);
        }else if(c.state.phase()==Phase::downloading)paint_state(dlg,c);
    }
    ++c.frame;if(c.state.phase()==Phase::downloading||c.state.phase()==Phase::starting)InvalidateRect(GetDlgItem(dlg,Indicator),nullptr,TRUE);
#if defined(CPV_UPDATE_TESTING)
    if(c.hooks&&c.hooks->pump)c.hooks->pump(dlg,c.state);
#endif
}
void draw_indicator(HDC dc,const RECT& bounds,const Context& c){
    FillRect(dc,&bounds,GetSysColorBrush(COLOR_3DFACE));
    const auto phase=c.state.phase();const bool complete=phase==Phase::ready||(phase==Phase::error&&c.state.retry()==Operation::launch);
    const int x=(bounds.left+bounds.right)/2,y=(bounds.top+bounds.bottom)/2;
    const int width=static_cast<int>(bounds.right-bounds.left),height=static_cast<int>(bounds.bottom-bounds.top);
    const int radius=std::max(4,std::min(width,height)/2-2);
    if(complete){
        HPEN pen=CreatePen(PS_SOLID,std::max(1,radius/5),RGB(0,128,0));const auto old_pen=SelectObject(dc,pen),old_brush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
        Ellipse(dc,x-radius,y-radius,x+radius+1,y+radius+1);POINT points[]{{x-radius/2,y},{x-radius/8,y+radius/3},{x+radius/2,y-radius/3}};Polyline(dc,points,3);SelectObject(dc,old_brush);SelectObject(dc,old_pen);DeleteObject(pen);
    }else if(phase==Phase::downloading||phase==Phase::starting){
        // A three-pixel GDI ellipse with a null pen can have no visible
        // interior. Fill each dot in horizontal spans, including at 96 DPI.
        const int dot=std::max(2,radius/5);
        const auto brush=static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        const auto previous=GetDCBrushColor(dc);
        for(unsigned i=0;i<8;++i){
            const double angle=i*3.14159265358979323846/4;
            const int cx=x+int(std::lround(std::cos(angle)*(radius-dot)));
            const int cy=y+int(std::lround(std::sin(angle)*(radius-dot)));
            const unsigned shade=65+((i+8-c.frame%8)%8)*23;
            SetDCBrushColor(dc,RGB(shade,shade,shade));
            for(int row=-dot;row<=dot;++row){
                const int half=int(std::sqrt(double(dot*dot-row*row)));
                RECT span{cx-half,cy+row,cx+half+1,cy+row+1};
                FillRect(dc,&span,brush);
            }
        }
        SetDCBrushColor(dc,previous);
    }
}
LRESULT CALLBACK indicator_proc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    if(message==WM_PAINT||message==WM_PRINTCLIENT){
        PAINTSTRUCT ps{};
        const auto dc=message==WM_PAINT?BeginPaint(window,&ps):reinterpret_cast<HDC>(wp);
        if(dc){
            RECT bounds{};GetClientRect(window,&bounds);
            draw_indicator(dc,bounds,*reinterpret_cast<const Context*>(data));
        }
        if(message==WM_PAINT)EndPaint(window,&ps);
        return 0;
    }
    if(message==WM_ERASEBKGND)return 1;
    if(message==WM_NCDESTROY)RemoveWindowSubclass(window,indicator_proc,id);
    return DefSubclassProc(window,message,wp,lp);
}
LRESULT CALLBACK url_proc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(message==WM_KEYDOWN&&wp=='A'&&(GetKeyState(VK_CONTROL)&0x8000)){SendMessageW(window,EM_SETSEL,0,-1);return 0;}
    if(message==WM_NCDESTROY)RemoveWindowSubclass(window,url_proc,1);
    return DefSubclassProc(window,message,wp,lp);
}
bool copy_repository_url(HWND owner){
    const auto url=widen(repository_url);const auto bytes=(url.size()+1)*sizeof(wchar_t);
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!block)return false;
    auto* destination=GlobalLock(block);if(!destination){GlobalFree(block);return false;}
    std::memcpy(destination,url.c_str(),bytes);GlobalUnlock(block);
    if(!OpenClipboard(owner)){GlobalFree(block);return false;}
    bool copied=false;
    if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,block)){copied=true;block=nullptr;}
    CloseClipboard();if(block)GlobalFree(block);return copied;
}
INT_PTR dispatch(HWND dlg,UINT message,WPARAM wp,LPARAM lp){
    auto* context=reinterpret_cast<Context*>(GetWindowLongPtrW(dlg,DWLP_USER));
    if(message==WM_INITDIALOG){
        context=reinterpret_cast<Context*>(lp);SetWindowLongPtrW(dlg,DWLP_USER,reinterpret_cast<LONG_PTR>(context));auto& c=*context;
        if(!arrange(dlg,c))win_error("Unable to prepare the Update dialog");
        if(!SetWindowSubclass(GetDlgItem(dlg,Indicator),indicator_proc,1,reinterpret_cast<DWORD_PTR>(context))||
           !SetWindowSubclass(GetDlgItem(dlg,Url),url_proc,1,0)||!SetTimer(dlg,timer_id,80,nullptr))throw std::runtime_error("Unable to initialize the native update dialog.");
        SendDlgItemMessageW(dlg,Url,EM_SETSEL,0,0);SetFocus(GetDlgItem(dlg,Check));paint_state(dlg,c);return FALSE;
    }
    if(!context)return FALSE;
    auto& c=*context;
    if(message==ui::dpi_changed){PostMessageW(dlg,ui::refresh,0,0);return FALSE;}
    if(message==ui::refresh){
#ifdef CPV_UPDATE_TESTING
        SetWindowLongPtrW(dlg,DWLP_MSGRESULT,arrange(dlg,c,static_cast<int>(wp)));return TRUE;
#else
        return arrange(dlg,c);
#endif
    }
    if(message==WM_DRAWITEM){
        const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if(ui::divider(d))return TRUE;
        if(d.CtlID==Copy){ui::draw_copy(d,c.layout.dpi);return TRUE;}
    }
    if(message==WM_TIMER&&wp==timer_id){poll(dlg,c);return TRUE;}
    if((message==WM_CTLCOLORSTATIC||message==WM_CTLCOLOREDIT)&&reinterpret_cast<HWND>(lp)==GetDlgItem(dlg,Url)){
        const auto dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,RGB(28,66,100));SetBkColor(dc,GetSysColor(COLOR_3DFACE));return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_3DFACE));
    }
    if(message==WM_COMMAND){
        const int id=LOWORD(wp);
        if(id==IDCANCEL){stop(c);EndDialog(dlg,IDCANCEL);return TRUE;}
        if(HIWORD(wp)==BN_CLICKED&&id==Copy){
            if(!copy_repository_url(dlg)){
                c.message=L"Unable to copy the repository address. Please try again.";
                paint_state(dlg,c);
            }
            return TRUE;
        }
        if(HIWORD(wp)==BN_CLICKED&&id==Check&&!c.state.busy()){start(dlg,c,Operation::check);return TRUE;}
        if(HIWORD(wp)==BN_CLICKED&&id==Action&&!c.state.busy()&&c.state.release()){
            const bool reload=c.state.phase()==Phase::ready||(c.state.phase()==Phase::error&&c.state.retry()==Operation::launch);start(dlg,c,reload?Operation::launch:Operation::download);return TRUE;
        }
    }
    if(message==WM_CLOSE){stop(c);EndDialog(dlg,IDCANCEL);return TRUE;}
    if(message==WM_DESTROY){KillTimer(dlg,timer_id);if(c.job)c.job->stop.request_stop();return TRUE;}
    return FALSE;
}
INT_PTR CALLBACK proc(HWND dlg,UINT message,WPARAM wp,LPARAM lp){
    try{return dispatch(dlg,message,wp,lp);}catch(...){auto* c=reinterpret_cast<Context*>(GetWindowLongPtrW(dlg,DWLP_USER));if(c){c->failed=true;stop(*c);}EndDialog(dlg,-2);return TRUE;}
}
bool show(Context& context){
    std::vector<WORD> bytes;
    auto word=[&](WORD n){bytes.push_back(n);};auto dword=[&](DWORD n){word(static_cast<WORD>(n));word(static_cast<WORD>(n>>16));};auto text=[&](const wchar_t* value){while(*value)word(static_cast<WORD>(*value++));word(0);};
    dword(WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER);dword(0);word(12);word(0);word(0);word(272);word(138);word(0);word(0);text(L"Update Classic Photo Viewer");word(9);text(L"Segoe UI");
    auto item=[&](DWORD style,WORD x,WORD y,WORD w,WORD h,WORD id,WORD cls,const wchar_t* caption){if(bytes.size()%2)word(0);dword(style|WS_CHILD|WS_VISIBLE);dword(0);word(x);word(y);word(w);word(h);word(id);word(0xffff);word(cls);text(caption);word(0);};
    const std::wstring header=L"Version "+std::wstring(version_text)+L"   \u00b7   "+build_text;
    auto add=[&](DWORD style,WORD id,WORD cls,const wchar_t* label){item(style,0,0,1,1,id,cls,label);};
    add(SS_LEFT,Name,0x82,L"Classic Photo Viewer UI");
    add(SS_LEFT,VersionLabel,0x82,header.c_str());
    add(SS_OWNERDRAW,ui::rule_id,0x82,L"");
    const auto url=widen(repository_url);
    add(ES_READONLY|ES_MULTILINE|WS_TABSTOP,Url,0x81,url.c_str());
    add(BS_OWNERDRAW|WS_TABSTOP,Copy,0x80,L"Copy");
    add(SS_LEFT,Copyright,0x82,L"Copyright (c) 2026 matedwq");
    add(BS_DEFPUSHBUTTON|WS_TABSTOP,Check,0x80,L"Check for updates");
    add(SS_LEFT|SS_NOPREFIX,Status,0x82,L"");
    add(SS_LEFT,NewVersion,0x82,L"");
    add(SS_LEFT,Indicator,0x82,L"");
    add(BS_PUSHBUTTON|WS_TABSTOP,Action,0x80,L"Download&&Install");
    add(BS_PUSHBUTTON|WS_TABSTOP,IDCANCEL,0x80,L"Close");
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),reinterpret_cast<const DLGTEMPLATE*>(bytes.data()),context.owner,proc,reinterpret_cast<LPARAM>(&context));return result!=-1&&result!=-2&&!context.failed;
}
}
bool show_update(HWND owner,const std::wstring& current_image){
    try{update_detail::Context context;context.owner=owner;context.image=current_image;context.transport=update::native_transport();return update_detail::show(context);}catch(...){return false;}
}
#if defined(CPV_UPDATE_TESTING)
namespace update::test {
bool show(HWND owner,const std::wstring& current_image,Hooks hooks){
    try{if(!hooks.transport)return false;update_detail::Context context;context.owner=owner;context.image=current_image;context.transport=hooks.transport;context.hooks=std::move(hooks);return update_detail::show(context);}catch(...){return false;}
}
bool worker_active() noexcept{return update_detail::worker_busy.load();}
CleanupTrace take_cleanup_trace(){
    const std::lock_guard lock(update_detail::cleanup_trace_mutex);
    CleanupTrace result;result.events.swap(update_detail::cleanup_trace.events);
    result.overflow=update_detail::cleanup_trace_overflow.exchange(false);return result;
}
}
#endif
}
