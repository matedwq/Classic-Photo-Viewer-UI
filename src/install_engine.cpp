#include "build_architecture.hpp"
#include "install_engine.hpp"
#include "install_cleanup.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <aclapi.h>
#include <sddl.h>
#include "install_state.hpp"
#include "format_registry.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

namespace cpv::install {
namespace fs=std::filesystem;
namespace {
constexpr wchar_t journal_name[]=L"install-transaction.cpv";
constexpr wchar_t state_value[]=L"InstallState";
constexpr wchar_t application_key[]=L"Software\\matedwq\\ClassicPhotoViewer";
constexpr wchar_t capability_key[]=L"Software\\matedwq\\ClassicPhotoViewer\\Capabilities";
constexpr wchar_t uninstall_key[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\ClassicPhotoViewer";
constexpr wchar_t prog_id[]=L"ClassicPhotoViewer.Image";
constexpr wchar_t app_registration[]=L"Classic Photo Viewer";

[[noreturn]] void fail(const char* message,DWORD code=0){
    throw std::runtime_error(std::string(message)+(code?" (Windows error "+std::to_string(code)+")":""));
}
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;
    Handle()=default;explicit Handle(HANDLE value):h(value){}
    ~Handle(){reset();}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    Handle(Handle&& other) noexcept:h(std::exchange(other.h,INVALID_HANDLE_VALUE)){}
    Handle& operator=(Handle&& other) noexcept {if(this!=&other){reset();h=std::exchange(other.h,INVALID_HANDLE_VALUE);}return *this;}
    bool valid() const noexcept{return h&&h!=INVALID_HANDLE_VALUE;}
    void reset(){if(valid())CloseHandle(h);h=INVALID_HANDLE_VALUE;}
};
struct Key {
    HKEY h{};~Key(){if(h)RegCloseKey(h);}
    Key()=default;Key(const Key&)=delete;Key& operator=(const Key&)=delete;
};
std::wstring path_spelling(const fs::path& path){
    auto value=path.native();
    if(value.size()==2&&value[1]==L':')value+=L'\\';
    if(value.size()>3&&value.back()==L'\\')value.pop_back();
    if(value.size()>=3&&value[1]==L':'){
        std::wstring expanded(32768,L'\0');
        const auto n=GetLongPathNameW(value.c_str(),expanded.data(),static_cast<DWORD>(expanded.size()));
        if(n&&n<expanded.size()){expanded.resize(n);value=std::move(expanded);}
    }
    if(value.size()>3&&value.back()==L'\\')value.pop_back();
    return value;
}
bool equal_path(const fs::path& a,const fs::path& b){
    // This is spelling normalization only (8.3 aliases / drive-root slash).
    // Operations still use the original paths and independently reject every
    // reparse component by handle before mutation.
    const auto x=path_spelling(a),y=path_spelling(b);
    return CompareStringOrdinal(x.c_str(),static_cast<int>(x.size()),y.c_str(),static_cast<int>(y.size()),TRUE)==CSTR_EQUAL;
}
std::string path_diagnostic(std::wstring_view value){
    const auto n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)return "(unprintable path)";
    std::string text(static_cast<std::size_t>(n),'\0');WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),text.data(),n,nullptr,nullptr);return text;
}
std::uint64_t filetime(FILETIME t){return (std::uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;}
std::wstring widen(std::string_view s){return {s.begin(),s.end()};}
std::string nonce(){
    GUID g{};if(FAILED(CoCreateGuid(&g)))fail("Cannot allocate transaction identity");
    constexpr char digits[]="0123456789abcdef";std::string s;
    for(auto b:std::span(reinterpret_cast<const unsigned char*>(&g),sizeof(g))){s+=digits[b>>4];s+=digits[b&15];}
    return s;
}
fs::path canonical_local(const fs::path& input){
    auto s=input.native();if(s.size()>3&&s.back()==L'\\')s.pop_back();
    if(s.size()<4||s.size()>240||!((s[0]>=L'A'&&s[0]<=L'Z')||(s[0]>=L'a'&&s[0]<=L'z'))||s[1]!=L':'||s[2]!=L'\\')fail("Installer requires a local absolute path of at most 240 characters");
    std::size_t start=3;
    for(std::size_t i=3;i<=s.size();++i)if(i==s.size()||s[i]==L'\\'){
        if(!safe_leaf(std::wstring_view(s).substr(start,i-start)))fail("Unsafe installer path component");start=i+1;
    }
    std::wstring full(32768,L'\0');const auto n=GetFullPathNameW(s.c_str(),static_cast<DWORD>(full.size()),full.data(),nullptr);
    if(!n||n>=full.size())fail("Cannot normalize installer path",GetLastError());full.resize(n);
    if(!equal_path(fs::path(full),fs::path(s)))fail("Installer path contains an alias or traversal");return fs::path(full);
}
std::optional<DWORD> attributes(const fs::path& path){
    auto a=GetFileAttributesW(path.c_str());if(a!=INVALID_FILE_ATTRIBUTES)return a;
    const auto e=GetLastError();if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)return std::nullopt;
    fail("Cannot inspect installation path",e);
}
std::wstring final_name(HANDLE file){
    std::wstring s(32768,L'\0');const auto n=GetFinalPathNameByHandleW(file,s.data(),static_cast<DWORD>(s.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    if(!n||n>=s.size())fail("Cannot resolve an installation file",GetLastError());s.resize(n);
    if(!s.starts_with(L"\\\\?\\")||s.starts_with(L"\\\\?\\UNC\\"))fail("Only local disk paths are supported");return s.substr(4);
}
// Holding every ancestor without FILE_SHARE_DELETE prevents directory rename
// or substitution for the lifetime of a transaction. Reparse points, including
// symlinks and junctions, are never followed.
struct LocalSecurity {
    PSECURITY_DESCRIPTOR value{};
    explicit LocalSecurity(const wchar_t* sddl){
        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,&value,nullptr))
            fail("Cannot create installation permissions",GetLastError());
    }
    ~LocalSecurity(){LocalFree(value);}
};
void require_protected_directory(HANDLE directory,bool leaf){
    PSID owner{};PACL acl{};PSECURITY_DESCRIPTOR descriptor{};
    if(GetSecurityInfo(directory,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
        &owner,nullptr,&acl,nullptr,&descriptor)!=ERROR_SUCCESS)fail("Cannot read folder permissions");
    struct Release{PSECURITY_DESCRIPTOR p;~Release(){LocalFree(p);}} release{descriptor};
    auto trusted=[](PSID sid){
        if(!sid||!IsValidSid(sid))return false;
        if(IsWellKnownSid(sid,WinBuiltinAdministratorsSid)||IsWellKnownSid(sid,WinLocalSystemSid))return true;
        // Windows Modules Installer owns the system Program Files directory.
        LPWSTR text=nullptr;if(!ConvertSidToStringSidW(sid,&text))return false;
        const bool ok=std::wstring_view(text)==L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464";
        LocalFree(text);return ok;
    };
    if(!acl||!trusted(owner))fail("Choose a folder managed by administrators, such as Program Files");
    const DWORD unsafe=GENERIC_WRITE|GENERIC_ALL|DELETE|WRITE_DAC|WRITE_OWNER|FILE_DELETE_CHILD|
        (leaf?(FILE_ADD_FILE|FILE_ADD_SUBDIRECTORY|FILE_WRITE_ATTRIBUTES|FILE_WRITE_EA):0);
    for(DWORD i=0;i<acl->AceCount;++i){
        void* raw{};if(!GetAce(acl,i,&raw))fail("Cannot inspect installation folder access");
        auto ace=static_cast<ACCESS_ALLOWED_ACE*>(raw);
        if(ace->Header.AceFlags&INHERIT_ONLY_ACE)continue;
        if(ace->Header.AceType==ACCESS_DENIED_ACE_TYPE)continue;
        if(ace->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE||
           ((ace->Mask&unsafe)&&!trusted(&ace->SidStart)))
            fail("The installation folder must not be writable or replaceable by standard users");
    }
}
struct Directories {
    std::vector<Handle> held;
    std::vector<fs::path> created;
    explicit Directories(const fs::path& path,bool create,bool machine=false,bool private_leaf=false){
        const auto p=canonical_local(path);fs::path current=p.root_path();
        auto hold=[&](const fs::path& item){
            Handle h(CreateFileW(item.c_str(),FILE_READ_ATTRIBUTES|((machine||private_leaf)?READ_CONTROL:0),FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
            if(!h.valid())fail("Cannot lock installation directory",GetLastError());
            BY_HANDLE_FILE_INFORMATION i{};
            if(!GetFileInformationByHandle(h.h,&i)||(i.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||!(i.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))fail("Installation directory is not a plain directory");
            const auto resolved=final_name(h.h);
            if(!equal_path(fs::path(resolved),item))throw std::runtime_error("Installation directory resolves to another path; requested="+path_diagnostic(item.native())+"; resolved="+path_diagnostic(resolved));
            if(machine||(private_leaf&&equal_path(item,p)))require_protected_directory(h.h,equal_path(item,p));
            held.push_back(std::move(h));
        };
        hold(current);
        for(const auto& part:p.relative_path()){
            current/=part;auto a=attributes(current);
            if(!a){
                if(!create)fail("Installation directory is missing");
                if(machine){
                    LocalSecurity sd(L"O:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;GRGX;;;BU)");
                    SECURITY_ATTRIBUTES security{sizeof(security),sd.value,FALSE};
                    if(!CreateDirectoryW(current.c_str(),&security))fail("Cannot create protected installation folder",GetLastError());
                }else if(!CreateDirectoryW(current.c_str(),nullptr))fail("Cannot create installation directory",GetLastError());
                created.push_back(current);
            }
            hold(current);
        }
    }
    ~Directories(){held.clear();for(auto i=created.rbegin();i!=created.rend();++i)RemoveDirectoryW(i->c_str());}
    void recheck() const {for(const auto& h:held){BY_HANDLE_FILE_INFORMATION i{};if(!GetFileInformationByHandle(h.h,&i)||(i.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))fail("Installation directory changed");}}
};
void leave_cleanup_directory(const fs::path& directory){
    std::wstring current(32768,L'\0');const auto n=GetCurrentDirectoryW(static_cast<DWORD>(current.size()),current.data());
    if(!n||n>=current.size())fail("Cannot inspect temporary setup working directory",GetLastError());current.resize(n);
    if(!equal_path(fs::path(current),directory))return;
    // Windows locks a process's current directory. This final cleanup runs in
    // the standalone Setup process, after all absolute-path installation work.
    // Its verified parent remains held by Directories while we leave it.
    const auto parent=directory.parent_path();
    if(!SetCurrentDirectoryW(parent.c_str()))fail("Cannot leave temporary setup working directory",GetLastError());
    current.resize(32768);const auto changed=GetCurrentDirectoryW(static_cast<DWORD>(current.size()),current.data());
    if(!changed||changed>=current.size())fail("Cannot confirm temporary setup working directory",GetLastError());current.resize(changed);
    if(!equal_path(fs::path(current),parent))fail("Temporary setup working directory changed unexpectedly");
}
void cleanup_trace(const char* action,const char* stage,DWORD error=ERROR_SUCCESS,const char* detail="") noexcept {
    std::fprintf(stderr,"INSTALL_CLEANUP action=%s stage=%s win32=%lu detail=%.512s\n",action,stage,static_cast<unsigned long>(error),detail);
    std::fflush(stderr);
}
bool cleanup_failure(const char* action,const char* stage,DWORD error,const char* detail="") noexcept {cleanup_trace(action,stage,error,detail);return false;}
struct Mutex {
    Handle value;
    explicit Mutex(const fs::path& path,bool machine=false){
        auto s=path.native();for(auto& c:s)c=static_cast<wchar_t>(std::towlower(c));
        auto hash=sha256({reinterpret_cast<const std::uint8_t*>(s.data()),s.size()*sizeof(wchar_t)});
        const auto name=machine?std::wstring(L"Global\\CPV.Install.Machine"):L"Local\\CPV.Install."+widen(hash);
        value=Handle(CreateMutexW(nullptr,FALSE,name.c_str()));if(!value.valid())fail("Cannot serialize installation",GetLastError());
        const auto wait=WaitForSingleObject(value.h,0);if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)fail("Another installation or update is active");
    }
    ~Mutex(){if(value.valid())ReleaseMutex(value.h);}
};
std::vector<std::uint8_t> read_open_file(HANDLE file,const fs::path& path,std::size_t limit){
    BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER size{};
    if(GetFileType(file)!=FILE_TYPE_DISK||!GetFileInformationByHandle(file,&info)||(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||info.nNumberOfLinks!=1||!GetFileSizeEx(file,&size)||size.QuadPart<0||std::uint64_t(size.QuadPart)>limit)fail("Unsafe, linked or oversized installation file");
    if(!equal_path(path,fs::path(final_name(file))))fail("Installation file resolves to another path");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size.QuadPart));
    std::size_t p=0;while(p<bytes.size()){DWORD got=0;const auto n=static_cast<DWORD>(std::min<std::size_t>(bytes.size()-p,1024*1024));if(!ReadFile(file,bytes.data()+p,n,&got,nullptr)||got!=n)fail("Reading installation file failed",GetLastError());p+=got;}
    BY_HANDLE_FILE_INFORMATION after{};
    if(!GetFileInformationByHandle(file,&after)||info.nFileIndexHigh!=after.nFileIndexHigh||info.nFileIndexLow!=after.nFileIndexLow||info.nFileSizeHigh!=after.nFileSizeHigh||info.nFileSizeLow!=after.nFileSizeLow||filetime(info.ftLastWriteTime)!=filetime(after.ftLastWriteTime))fail("Installation file changed while reading");
    return bytes;
}
std::vector<std::uint8_t> read_file(const fs::path& path,std::size_t limit){
    Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    if(!file.valid())fail("Cannot read an installation file",GetLastError());return read_open_file(file.h,path,limit);
}
fs::path local_appdata(){
    PWSTR value=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&value))||!value)fail("Cannot locate private update storage");fs::path path(value);CoTaskMemFree(value);return canonical_local(path);
}
void private_directory(HANDLE directory){
    Handle token;HANDLE raw=nullptr;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))fail("Cannot inspect update owner",GetLastError());token=Handle(raw);
    DWORD size=0;GetTokenInformation(token.h,TokenUser,nullptr,0,&size);if(!size||size>16384)fail("Invalid update owner token");std::vector<std::uint8_t> info(size);
    if(!GetTokenInformation(token.h,TokenUser,info.data(),size,&size))fail("Cannot read update owner",GetLastError());const auto user=reinterpret_cast<TOKEN_USER*>(info.data())->User.Sid;
    BYTE system_buffer[SECURITY_MAX_SID_SIZE]{};DWORD system_size=sizeof(system_buffer);if(!CreateWellKnownSid(WinLocalSystemSid,nullptr,system_buffer,&system_size))fail("Cannot identify update system owner");
    PSECURITY_DESCRIPTOR descriptor=nullptr;PACL dacl=nullptr;
    if(GetSecurityInfo(directory,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,nullptr,nullptr,&dacl,nullptr,&descriptor)!=ERROR_SUCCESS)fail("Cannot inspect update directory protection");
    struct Free{PSECURITY_DESCRIPTOR p;~Free(){LocalFree(p);}} free{descriptor};
    SECURITY_DESCRIPTOR_CONTROL control{};DWORD revision=0;
    if(!GetSecurityDescriptorControl(descriptor,&control,&revision)||!(control&SE_DACL_PROTECTED)||!dacl||dacl->AceCount!=2)fail("Update directory is not private to this user");
    bool seen_user=false,seen_system=false;
    for(DWORD i=0;i<dacl->AceCount;++i){void* ace=nullptr;if(!GetAce(dacl,i,&ace))fail("Invalid update directory ACL");auto* allowed=static_cast<ACCESS_ALLOWED_ACE*>(ace);
        if(allowed->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE||(allowed->Mask&FILE_ALL_ACCESS)!=FILE_ALL_ACCESS)fail("Unexpected update directory access rule");
        const auto sid=static_cast<PSID>(&allowed->SidStart);if(EqualSid(sid,user)){if(seen_user)fail("Duplicate update owner");seen_user=true;}else if(EqualSid(sid,system_buffer)){if(seen_system)fail("Duplicate update system owner");seen_system=true;}else fail("Update directory permits an unrelated account");
    }
    if(!seen_user||!seen_system)fail("Incomplete update directory protection");
}
struct StagingProof {
    fs::path directory,setup,marker;
    Directories directories;
    Handle directory_security,setup_file,marker_file;
    StagingProof(const Request& request,std::span<const std::uint8_t> setup_bytes):directory(local_appdata()/(std::wstring(update_staging_prefix)+widen(request.staging_token))),setup(directory/fs::path(setup_filename)),marker(directory/fs::path(update_staging_marker)),directories(directory,false){
        const auto expected=staging_marker(request.staging_token,request.setup_sha256);
        if(!equal_path(executable_path(),setup)||sha256(setup_bytes)!=request.setup_sha256)fail("Setup does not match the verified private update package");
        directory_security=Handle(CreateFileW(directory.c_str(),READ_CONTROL|FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));if(!directory_security.valid())fail("Cannot verify private update directory",GetLastError());private_directory(directory_security.h);
        setup_file=Handle(CreateFileW(setup.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));marker_file=Handle(CreateFileW(marker.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!setup_file.valid()||!marker_file.valid())fail("Cannot bind private update package files",GetLastError());
        if(sha256(read_open_file(setup_file.h,setup,payload_limit))!=request.setup_sha256)fail("Private Setup file changed");
        const auto value=read_open_file(marker_file.h,marker,1024);if(std::string(value.begin(),value.end())!=expected)fail("Private update marker mismatch");
    }
};
void write_new(const fs::path& path,std::span<const std::uint8_t> bytes){
    Handle file(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!file.valid())fail("Cannot stage installation file",GetLastError());
    std::size_t p=0;while(p<bytes.size()){DWORD done=0;const auto n=static_cast<DWORD>(std::min<std::size_t>(bytes.size()-p,1024*1024));if(!WriteFile(file.h,bytes.data()+p,n,&done,nullptr)||done!=n)fail("Writing installation file failed",GetLastError());p+=done;}
    if(!FlushFileBuffers(file.h))fail("Flushing installation file failed",GetLastError());
}
FileRecord record(std::wstring name,std::span<const std::uint8_t> data){return {std::move(name),data.size(),sha256(data)};}
bool matches(const fs::path& path,const FileRecord& expected){
    if(!attributes(path))return false;const auto bytes=read_file(path,payload_limit);return bytes.size()==expected.bytes&&sha256(bytes)==expected.hash;
}
// FileDispositionInfoEx, DELETE | POSIX_SEMANTICS. NTFS removes the
// name immediately and releases a mapped image after the last section closes.
bool unlink_image(HANDLE h){
    struct Disposition {DWORD flags;} disposition{0x1|0x2};
    if(SetFileInformationByHandle(h,static_cast<FILE_INFO_BY_HANDLE_CLASS>(21),&disposition,sizeof(disposition)))return true;
    FILE_DISPOSITION_INFO ordinary{TRUE};
    return SetFileInformationByHandle(h,FileDispositionInfo,&ordinary,sizeof(ordinary))!=FALSE;
}
Handle open_image_for_removal(const fs::path& path){
    return Handle(CreateFileW(path.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
}
// A mapped image can reject even POSIX disposition. In this case move
// just the verified image to a unique private directory on the same volume.
// The transaction's independent byte backup remains available for rollback.
struct RetiredProviders {
    bool machine;
    fs::path directory;
    std::unique_ptr<Directories> guard;
    struct Image {fs::path path;Handle file;};
    std::vector<Image> images;
    explicit RetiredProviders(bool machine_scope):machine(machine_scope){}
    void retire(const fs::path& path,Handle file){
        if(unlink_image(file.h))return;
        if(!guard){
            // Machine installation ancestors have already been verified
            // and held. Isolated tests stay entirely inside their sandbox.
            const auto base=machine?path.parent_path().parent_path():path.parent_path();
            directory=base/(L".cpv-"+widen(nonce()));
            LocalSecurity sd(L"O:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)");
            SECURITY_ATTRIBUTES security{sizeof(security),sd.value,FALSE};
            if(!CreateDirectoryW(directory.c_str(),machine?&security:nullptr))
                fail("Cannot reserve provider cleanup folder",GetLastError());
            try{guard=std::make_unique<Directories>(directory,false,machine);}
            catch(...){RemoveDirectoryW(directory.c_str());throw;}
        }
        const auto to=directory/(std::to_wstring(images.size())+L".tmp");
        images.push_back({to,std::move(file)});
        if(!MoveFileExW(path.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH)){
            const auto error=GetLastError();images.pop_back();
            fail("Cannot move the old thumbnail provider out of use",error);
        }
    }
    bool finish() noexcept {
        if(!guard)return false;
        // Give the shell a short chance to release its image after the
        // association notification. Reuse the verified handles throughout.
        bool pending=false;
        for(int attempt=0;attempt<11;++attempt){
            pending=false;
            for(auto& image:images)if(image.file.valid()){
                if(unlink_image(image.file.h))image.file.reset();
                else pending=true;
            }
            if(!pending||!machine||attempt==10)break;
            Sleep(100);
        }
        for(auto& image:images)if(image.file.valid()){
            if(machine&&!MoveFileExW(image.path.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT))
                cleanup_trace("thumbnail","cannot_schedule_retired_image",GetLastError());
            image.file.reset();
        }
        guard.reset();
        if(!RemoveDirectoryW(directory.c_str())&&machine&&pending&&
            !MoveFileExW(directory.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT))
            cleanup_trace("thumbnail","cannot_schedule_retired_directory",GetLastError());
        return pending;
    }
    ~RetiredProviders(){finish();}
};
void remove_exact(const fs::path& path,const FileRecord& expected,RetiredProviders* retired=nullptr){
    if(path.filename()==thumbnail_filename){
        auto file=open_image_for_removal(path);
        if(!file.valid())fail("Close applications holding the thumbnail provider and retry",GetLastError());
        if(record(expected.name,read_open_file(file.h,path,payload_limit))!=expected)fail("Thumbnail provider changed before removal");
        if(retired)retired->retire(path,std::move(file));
        else if(!unlink_image(file.h))fail("Cannot remove the thumbnail provider",GetLastError());
        return;
    }
    if(!matches(path,expected))fail("Refusing to remove a changed installation file");
    if(!DeleteFileW(path.c_str()))fail("Cannot remove installation file; close applications using it",GetLastError());
}
void replace_file(const fs::path& destination,const fs::path& staged,bool exists,
                  RetiredProviders* retired=nullptr,const FileRecord* previous=nullptr){
    if(exists&&destination.filename()==thumbnail_filename){
        // ReplaceFileW can leave a ~RF*.TMP name for an Explorer mapping.
        if(MoveFileExW(staged.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return;
        if(!retired||!previous)fail("Cannot replace thumbnail provider",GetLastError());
        remove_exact(destination,*previous,retired);
        exists=false;
    }
    if(!exists){
        if(!MoveFileExW(staged.c_str(),destination.c_str(),MOVEFILE_WRITE_THROUGH))fail("Cannot publish staged installation file",GetLastError());
    }else if(!ReplaceFileW(destination.c_str(),staged.c_str(),nullptr,0,nullptr,nullptr))
        fail("Cannot replace installation file; close applications using it",GetLastError());
}
// Only process a prior ReplaceFileW remnant after commit, under the held
// installation directory. Neither the name nor PE metadata proves ownership.
void cleanup_old_providers(const fs::path& root,const State& previous,RetiredProviders& retired) noexcept {
    static constexpr std::string_view released[]{
        "f132be14f971236479a5fb812714adfefb27f32a6a75132414b2f8daed18f326", // 0.0.8
        "5e0e0450335d81d5c3fb9cb38eec8436634823ee574b70b9a0d6d0ca164f445a", // 0.0.7.4
        "0e8e9faa23dafe730c4eb07285f75aab9449848336faa162e73979fced846d81", // 0.0.7.3
        "5eeac344ed4b4733e7ef78c2837547e6747f76e52e50512705ea4e1496f607e6", // 0.0.7.2
        "ec8c33e4826ab975aa2f98a7438475b6f5e5cce4824f9536c9b2a335d0269448", // 0.0.7.1
        "ee2bdd671a078589ab941c80b4526e06e4ab9e6040ea993192b6dfa9b6de3fc8", // 0.0.7
        "1e64bd39ca77fe0d7ed9aaff5dfc6f226b8d37d6f9cad44ca5719ef2ac2c1e3d", // 0.0.6
        "b99d714192e59c4115a6c41486546928db3b8e100fd65b57b25f95c1862051ef", // 0.0.5.4
        "a6cee99972f37cd3be6be838a45cf9c81482a8c3e01dfd44be9388b9497b4ff5", // 0.0.5.3
        "e85150183d636828bda3f55ce06d87eb0bdec89fe0e8c1b3010c8a2de8fa942f"  // 0.0.5.2
    };
    try{
        for(const auto& entry:fs::directory_iterator(root)){
            const auto name=entry.path().filename().native();
            if(name.size()!=15||!name.starts_with(L"~RF")||_wcsicmp(name.c_str()+11,L".TMP")||
                !std::all_of(name.begin()+3,name.begin()+11,[](wchar_t c){return std::iswxdigit(c)!=0;}))continue;
            try{
                auto file=open_image_for_removal(entry.path());
                if(!file.valid())continue;
                const auto hash=sha256(read_open_file(file.h,entry.path(),8*1024*1024));
                const bool owned=previous.files.size()==3&&previous.files[2].hash==hash;
                if(!owned&&std::find(std::begin(released),std::end(released),hash)==std::end(released))continue;
                retired.retire(entry.path(),std::move(file));
            }catch(const std::exception&){continue;} // unrelated, unsafe or changed
        }
    }catch(const std::exception&){cleanup_trace("thumbnail","legacy_directory_unavailable");}
}
HKEY registry_root(const Environment& env){return env.machine_scope()?HKEY_LOCAL_MACHINE:HKEY_CURRENT_USER;}
std::wstring full_key(const Environment& env,std::wstring_view key){
    if(!key.starts_with(L"Software\\")||key.size()>512||key.find(L"..")!=std::wstring_view::npos||key.find(L'/')!=std::wstring_view::npos)fail("Invalid installer registry path");
    return env.registry_prefix().empty()?std::wstring(key):env.registry_prefix()+L"\\"+std::wstring(key);
}
bool key_exists(const Environment& env,std::wstring_view name){
    const auto path=full_key(env,name);Key k;
    auto e=RegOpenKeyExW(registry_root(env),path.c_str(),REG_OPTION_OPEN_LINK,KEY_QUERY_VALUE|KEY_WOW64_64KEY,&k.h);
    if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)return false;if(e!=ERROR_SUCCESS)fail("Cannot inspect application registration",e);
    DWORD type=0,size=0;e=RegQueryValueExW(k.h,L"SymbolicLinkValue",nullptr,&type,nullptr,&size);
    if(e==ERROR_SUCCESS&&type==REG_LINK)fail("Registry symbolic links are not permitted");return true;
}
void check_registry_path(const Environment& env,std::wstring_view key){
    for(std::size_t p=key.find(L'\\');p!=std::wstring_view::npos;p=key.find(L'\\',p+1)){
        if(p<=8)continue;key_exists(env,key.substr(0,p));
    }
    key_exists(env,key);
}
std::optional<RegistryData> query(const Environment& env,std::wstring_view key,std::wstring_view name){
    check_registry_path(env,key);const auto path=full_key(env,key);Key k;
    auto e=RegOpenKeyExW(registry_root(env),path.c_str(),REG_OPTION_OPEN_LINK,KEY_QUERY_VALUE|KEY_WOW64_64KEY,&k.h);
    if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)return std::nullopt;if(e!=ERROR_SUCCESS)fail("Cannot read application registration",e);
    RegistryData d;DWORD type=0,size=0;e=RegQueryValueExW(k.h,std::wstring(name).c_str(),nullptr,&type,nullptr,&size);
    if(e==ERROR_FILE_NOT_FOUND)return std::nullopt;if(e!=ERROR_SUCCESS||size>registry_limit(key,name))fail("Invalid or oversized registration value",e);
    d.bytes.resize(size);auto again=size;
    d.type=static_cast<std::uint32_t>(type);e=RegQueryValueExW(k.h,std::wstring(name).c_str(),nullptr,&type,d.bytes.data(),&again);
    if(e!=ERROR_SUCCESS||size!=again||type!=d.type)fail("Application registration changed while reading",e);return d;
}
void put(const Environment& env,std::wstring_view key,std::wstring_view name,const std::optional<RegistryData>& value){
    check_registry_path(env,key);const auto path=full_key(env,key);Key k;LSTATUS e=0;
    if(value){
        DWORD disposition=0;e=RegCreateKeyExW(registry_root(env),path.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,KEY_SET_VALUE|KEY_WOW64_64KEY,nullptr,&k.h,&disposition);
        if(e!=ERROR_SUCCESS)fail("Cannot create application registration",e);
        e=RegSetValueExW(k.h,std::wstring(name).c_str(),0,value->type,value->bytes.data(),static_cast<DWORD>(value->bytes.size()));
    }else{
        e=RegOpenKeyExW(registry_root(env),path.c_str(),REG_OPTION_OPEN_LINK,KEY_SET_VALUE|KEY_WOW64_64KEY,&k.h);
        if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)return;if(e!=ERROR_SUCCESS)fail("Cannot open owned registration",e);
        e=RegDeleteValueW(k.h,std::wstring(name).c_str());if(e==ERROR_FILE_NOT_FOUND)return;
    }
    if(e!=ERROR_SUCCESS)fail("Cannot update application registration",e);
    if(RegFlushKey(k.h)!=ERROR_SUCCESS)fail("Cannot flush application registration");
}
RegistryData string_value(std::wstring_view s){
    RegistryData d;d.type=REG_SZ;d.bytes.resize((s.size()+1)*2);
    for(std::size_t i=0;i<s.size();++i){d.bytes[i*2]=static_cast<std::uint8_t>(s[i]);d.bytes[i*2+1]=static_cast<std::uint8_t>(static_cast<unsigned>(s[i])>>8);}return d;
}
RegistryData dword_value(DWORD value){RegistryData d;d.type=REG_DWORD;for(unsigned i=0;i<4;++i)d.bytes.push_back(static_cast<std::uint8_t>(value>>(i*8)));return d;}
std::wstring thumbnail_class_key(){return L"Software\\Classes\\CLSID\\"+std::wstring(thumbnail_clsid);}
std::wstring thumbnail_key(std::wstring_view extension){return L"Software\\Classes\\"+std::wstring(extension)+L"\\shellex\\"+std::wstring(thumbnail_slot);}
std::vector<std::wstring> thumbnail_extensions(bool eligible_only){
    std::vector<std::wstring> extensions;for(const auto& format:cpv::registered_formats)if(!eligible_only||format.thumbnail_eligible)extensions.emplace_back(format.extension);
    std::sort(extensions.begin(),extensions.end());return extensions;
}
std::vector<RegistryRecord> registration(const fs::path& root,const Version& version,std::string_view owner,bool associations,std::uint32_t components=viewer_component,std::span<const std::wstring> extensions={},std::uint32_t schema=2,AssociationSet selected=all_associations()){
    std::vector<RegistryRecord> values;const auto viewer=root/fs::path(viewer_filename),setup=root/fs::path(schema==3?uninstall_filename:setup_filename);
    const auto command=quote_argument(viewer.native())+L" \"%1\"";
    auto add=[&](std::wstring key,std::wstring name,RegistryData data){values.push_back({std::move(key),std::move(name),std::move(data)});};
    auto str=[&](std::wstring key,std::wstring name,std::wstring_view value){add(std::move(key),std::move(name),string_value(value));};
    str(application_key,L"InstallOwner",widen(owner));str(application_key,L"InstallDirectory",root.native());
    str(uninstall_key,L"DisplayName",L"Classic Photo Viewer");str(uninstall_key,L"Publisher",L"matedwq");str(uninstall_key,L"DisplayVersion",widen(version_string(version)));
    str(uninstall_key,L"InstallLocation",root.native());str(uninstall_key,L"DisplayIcon",quote_argument(viewer.native())+L",0");
    str(uninstall_key,L"UninstallString",quote_argument(setup.native())+L" --uninstall");str(uninstall_key,L"QuietUninstallString",quote_argument(setup.native())+L" --uninstall --quiet");
    // Reconstruct legacy values exactly for ownership checks on upgrade.
    if(schema<3)str(uninstall_key,L"ModifyPath",quote_argument(setup.native())+(schema==1?L" --repair":L""));
    str(uninstall_key,L"URLInfoAbout",L"https://github.com/matedwq/Classic-Photo-Viewer-UI");add(uninstall_key,L"NoRepair",dword_value(schema==3));add(uninstall_key,L"NoModify",dword_value(schema==3));
    if(associations){
        str(capability_key,L"ApplicationName",app_registration);str(capability_key,L"ApplicationDescription",L"Native read-only image viewer");str(capability_key,L"ApplicationIcon",quote_argument(viewer.native())+L",0");
        str(L"Software\\RegisteredApplications",app_registration,capability_key);
        const auto prog=L"Software\\Classes\\"+std::wstring(prog_id);
        str(prog,L"",L"Classic Photo Viewer image");str(prog+L"\\DefaultIcon",L"",quote_argument(viewer.native())+L",0");str(prog+L"\\shell\\open\\command",L"",command);
        const auto app=L"Software\\Classes\\Applications\\"+std::wstring(viewer_filename);
        str(app,L"FriendlyAppName",app_registration);str(app+L"\\shell\\open\\command",L"",command);
        const auto app_path=L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\"+std::wstring(viewer_filename);
        str(app_path,L"",viewer.native());
        for(std::size_t i=0;i<cpv::registered_formats.size();++i){
            if(!selected.test(i))continue;
            const auto& format=cpv::registered_formats[i];
            str(std::wstring(capability_key)+L"\\FileAssociations",std::wstring(format.extension),prog_id);
            add(L"Software\\Classes\\"+std::wstring(format.extension)+L"\\OpenWithProgids",prog_id,RegistryData{REG_NONE,{}});
            str(app+L"\\SupportedTypes",std::wstring(format.extension),L"");
        }
    }
    if(components&thumbnail_component){
        const auto key=thumbnail_class_key();str(key,L"",L"Classic Photo Viewer Thumbnail Provider");
        str(key+L"\\InprocServer32",L"",(root/fs::path(thumbnail_filename)).native());str(key+L"\\InprocServer32",L"ThreadingModel",L"Apartment");
        // Explorer can resolve the active file class before the extension.
        // Only register under our own ProgID. Keep foreign extension slots intact.
        if(associations&&version>=Version{0,0,8,1})str(thumbnail_key(prog_id),L"",thumbnail_clsid);
        for(const auto& extension:extensions)str(thumbnail_key(extension),L"",thumbnail_clsid);
    }
    return values;
}
bool registry_identity(const RegistryRecord& a,const RegistryRecord& b){return a.key==b.key&&a.name==b.name;}
AssociationSet owned_associations(const State& state){
    AssociationSet selected;
    const auto key=std::wstring(capability_key)+L"\\FileAssociations";
    for(const auto& record:state.registry){
        if(record.key!=key)continue;
        for(std::size_t i=0;i<cpv::registered_formats.size();++i)
            if(record.name==cpv::registered_formats[i].extension)selected.set(i);
    }
    return selected;
}
void validate_owned_state(const State& state,const fs::path& root){
    const auto selected=owned_associations(state);
    auto expected=all_associations();
    static_assert(cpv::registered_formats[250].extension==L".lif");
    if(state.version<Version{1,5,9,0})
        for(std::size_t i=250;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[249].extension==L".svga");
    if(state.version<Version{1,5,6,0})expected.reset(249);
    static_assert(cpv::registered_formats[248].extension==L".arq");
    if(state.version<Version{1,5,4,0})expected.reset(248);
    static_assert(cpv::registered_formats[247].extension==L".nd2");
    if(state.version<Version{1,4,9,0})expected.reset(247);
    static_assert(cpv::registered_formats[241].extension==L".xwd");
    if(state.version<Version{1,4,7,0})
        for(std::size_t i=241;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[239].extension==L".xisf");
    if(state.version<Version{1,3,8,0})
        for(std::size_t i=239;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[230].extension==L".k25");
    if(state.version<Version{1,3,7,0})
        for(std::size_t i=230;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[229].extension==L".mdp");
    if(state.version<Version{1,3,6,0})
        for(std::size_t i=229;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[217].extension==L".miff");
    if(state.version<Version{0,9,8,0})
        for(std::size_t i=217;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[213].extension==L".afdesign");
    if(state.version<Version{0,9,5,0})
        for(std::size_t i=213;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[210].extension==L".wmz");
    if(state.version<Version{0,9,2,0})
        for(std::size_t i=210;i<cpv::registered_formats.size();++i)expected.reset(i);
    // Extension positions are append-only across installation state versions.
    static_assert(cpv::registered_formats[15].extension==L".jxl"&&cpv::registered_formats[16].extension==L".dng");
    if(state.version<Version{0,0,6,0})expected.reset(15);
    if(state.version<Version{0,0,7,0})expected.reset(16);
    static_assert(cpv::registered_formats[17].extension==L".cr2");
    static_assert(cpv::registered_formats[27].extension==L".psd");
    static_assert(cpv::registered_formats[36].extension==L".pcx");
    static_assert(cpv::registered_formats[80].extension==L".srf");
    static_assert(cpv::registered_formats[95].extension==L".ori");
    static_assert(cpv::registered_formats[102].extension==L".xcf");
    static_assert(cpv::registered_formats[174].extension==L".jph"&&cpv::registered_formats[175].extension==L".jhc");
    static_assert(cpv::registered_formats[176].extension==L".wpg"&&cpv::registered_formats[189].extension==L".jbig2");
    static_assert(cpv::registered_formats[190].extension==L".jps"&&cpv::registered_formats[193].extension==L".thm");
    static_assert(cpv::registered_formats[194].extension==L".tvg");
    static_assert(cpv::registered_formats[198].extension==L".cpt");
    static_assert(cpv::registered_formats[200].extension==L".six");
    if(state.version<Version{0,6,8,0})
        for(std::size_t i=200;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,6,2,0})
        for(std::size_t i=198;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,5,9,0})
        for(std::size_t i=194;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,5,6,0})
        for(std::size_t i=190;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,4,7,0})
        for(std::size_t i=176;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,4,4,0}){expected.reset(174);expected.reset(175);}
    static_assert(cpv::registered_formats[172].extension==L".gpr"&&cpv::registered_formats[173].extension==L".mdc");
    if(state.version<Version{0,4,1,0}){expected.reset(172);expected.reset(173);}
    static_assert(cpv::registered_formats[171].extension==L".fb2");
    if(state.version<Version{0,3,2,0})expected.reset(171);
    static_assert(cpv::registered_formats[157].extension==L".dcm");
    if(state.version<Version{0,2,6,0})
        for(std::size_t i=157;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[146].extension==L".pdf");
    if(state.version<Version{0,2,5,0})
        for(std::size_t i=146;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[125].extension==L".bpg");
    if(state.version<Version{0,2,4,0})
        for(std::size_t i=125;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[115].extension==L".ktx");
    if(state.version<Version{0,2,3,0})
        for(std::size_t i=115;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[112].extension==L".rgbe");
    if(state.version<Version{0,2,2,0})
        for(std::size_t i=112;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,2,1,0})
        for(std::size_t i=102;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,2,0,0})
        for(std::size_t i=95;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,1,9,0})
        for(std::size_t i=88;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,1,2,0})
        for(std::size_t i=80;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,1,1,0})
        for(std::size_t i=36;i<cpv::registered_formats.size();++i)expected.reset(i);
    static_assert(cpv::registered_formats[34].extension==L".jp2");
    if(state.version<Version{0,1,0,0})
        for(std::size_t i=34;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,0,9,0})
        for(std::size_t i=27;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.version<Version{0,0,8,0})
        for(std::size_t i=17;i<cpv::registered_formats.size();++i)expected.reset(i);
    if(state.associations!=selected.any()||(state.schema==1&&state.associations&&selected!=expected))
        fail("Invalid association inventory in installation state");
    for(const auto& extension:state.thumbnail_extensions)if(!cpv::registered_extension(extension))fail("Ownership state contains an unsupported thumbnail extension");
    if(!equal_path(fs::path(state.directory),root)||state.registry!=registration(root,state.version,state.owner,state.associations,state.components,state.thumbnail_extensions,state.schema,selected))fail("Installation ownership state does not match this application and directory");
    std::set<std::wstring> allowed;
    for(const auto& r:state.registry){allowed.insert(r.key);for(std::size_t p=r.key.find(L'\\',9);p!=std::wstring::npos;p=r.key.find(L'\\',p+1))allowed.insert(r.key.substr(0,p));}
    for(const auto& key:state.created_keys)if(!allowed.contains(key))fail("Installation state contains an unrelated registry key");
}
std::optional<State> state_at(const Environment& env){
    const auto& root=env.directory();
    if(const auto data=query(env,application_key,state_value)){
        if(data->type!=REG_BINARY)fail("Unexpected installation record type");
        auto state=decode_state(data->bytes);
        if(state.schema!=3)fail("Unexpected machine installation record");
        validate_owned_state(state,root);
        return state;
    }
    const auto path=root/state_filename;
    if(!attributes(path))return std::nullopt;
    auto state=decode_state(read_file(path,state_limit));
    if(state.schema>=3)fail("Unexpected standalone installation record");
    validate_owned_state(state,root);
    return state;
}
std::vector<std::wstring> missing_keys(const Environment& env,const std::vector<RegistryEdit>& values){
    std::set<std::wstring> missing;
    for(const auto& v:values)if(v.after){
        for(std::size_t p=v.key.find(L'\\',9);p!=std::wstring::npos;p=v.key.find(L'\\',p+1))if(!key_exists(env,std::wstring_view(v.key).substr(0,p)))missing.insert(v.key.substr(0,p));
        if(!key_exists(env,v.key))missing.insert(v.key);
    }
    return {missing.begin(),missing.end()};
}
void remove_empty_keys(const Environment& env,const std::vector<std::wstring>& keys){
    auto ordered=keys;std::sort(ordered.begin(),ordered.end(),[](const auto& a,const auto& b){return a.size()>b.size();});
    for(const auto& key:ordered){
        const auto path=full_key(env,key);Key k;auto e=RegOpenKeyExW(registry_root(env),path.c_str(),REG_OPTION_OPEN_LINK,KEY_QUERY_VALUE|KEY_ENUMERATE_SUB_KEYS|KEY_WOW64_64KEY,&k.h);
        if(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)continue;if(e!=ERROR_SUCCESS)continue;
        DWORD subkeys=0,values=0;if(RegQueryInfoKeyW(k.h,nullptr,nullptr,nullptr,&subkeys,nullptr,nullptr,&values,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS||subkeys||values)continue;
        RegCloseKey(k.h);k.h=nullptr;RegDeleteKeyExW(registry_root(env),path.c_str(),KEY_WOW64_64KEY,0);
    }
}
struct PreparedFile {FileEdit edit;std::optional<std::vector<std::uint8_t>> before,after;};
PreparedFile file_edit(const fs::path& root,std::wstring name,std::optional<std::vector<std::uint8_t>> after){
    PreparedFile f;f.edit.name=name;if(attributes(root/name)){f.before=read_file(root/name,payload_limit);f.edit.before=record(name,*f.before);}if(after){f.edit.after=record(name,*after);f.after=std::move(after);}return f;
}
fs::path stage_path(const fs::path& root,const Journal& journal){return root/(L".cpv-txn-"+widen(journal.nonce));}
std::wstring part_name(std::wstring_view prefix,std::size_t index){return std::wstring(prefix)+L"-"+std::to_wstring(index);}
void validate_journal_scope(const Journal& j,const fs::path& root,const std::optional<std::wstring>& portable){
    if(!equal_path(fs::path(j.directory),root))fail("Recovery journal belongs to another directory");
    if(portable){if(j.files.size()!=1||j.files[0].name!=*portable||!j.registry.empty()||!j.created_keys.empty())fail("Portable update journal exceeds its file scope");}
    else {
        for(const auto& f:j.files)if(f.name!=viewer_filename&&f.name!=setup_filename&&f.name!=uninstall_filename&&f.name!=thumbnail_filename&&f.name!=state_filename)fail("Recovery journal contains an unrelated file");
        auto allowed=registration(root,Version{0,0,8,1},std::string(32,'0'),true,viewer_component|thumbnail_component,thumbnail_extensions(false));
        allowed.push_back({application_key,state_value,{}});
        std::set<std::wstring> keys;
        for(const auto& r:allowed){keys.insert(r.key);for(std::size_t p=r.key.find(L'\\',9);p!=std::wstring::npos;p=r.key.find(L'\\',p+1))keys.insert(r.key.substr(0,p));}
        for(const auto& r:j.registry)if(std::none_of(allowed.begin(),allowed.end(),[&](const auto& a){return a.key==r.key&&a.name==r.name;}))fail("Recovery journal contains unrelated registration");
        for(const auto& k:j.created_keys)if(!keys.contains(k))fail("Recovery journal contains an unrelated key");
    }
}
void cleanup_journal(const fs::path& root,const Journal& journal){
    const auto stage=stage_path(root,journal);Directories stage_guard(stage,false);
    for(std::size_t i=0;i<journal.files.size();++i){const auto& f=journal.files[i];
        for(const auto& pair:std::array<std::pair<std::wstring,const std::optional<FileRecord>*>,3>{{{part_name(L"before",i),&f.before},{part_name(L"after",i),&f.after},{part_name(L"undo",i),&f.before}}}){
            auto p=stage/pair.first;if(attributes(p)){if(!*pair.second)fail("Unexpected file in transaction directory");remove_exact(p,**pair.second);}
        }
    }
    const auto final=stage/L"commit";
    if(attributes(final)){auto data=read_file(final,state_limit);auto completed=journal;completed.committed=true;if(data!=encode_journal(completed))fail("Changed journal staging file");if(!DeleteFileW(final.c_str()))fail("Cannot remove journal staging file",GetLastError());}
    auto current=read_file(root/journal_name,state_limit);if(current!=encode_journal(journal))fail("Recovery journal changed");
    if(!DeleteFileW((root/journal_name).c_str()))fail("Cannot remove completed journal",GetLastError());
    stage_guard.held.clear();RemoveDirectoryW(stage.c_str()); // nonempty means an unrelated file is preserved
}
void rollback(const Environment& env,const fs::path& root,const Journal& journal){
    const auto stage=stage_path(root,journal);Directories stage_guard(stage,false);
    for(auto it=journal.registry.rbegin();it!=journal.registry.rend();++it){
        const auto current=query(env,it->key,it->name);if(current==it->before)continue;
        if(current!=it->after)fail("Registration changed externally during rollback; recovery files retained");put(env,it->key,it->name,it->before);
    }
    for(std::size_t k=journal.files.size();k>0;--k){const auto i=k-1;const auto& f=journal.files[i];const auto destination=root/f.name;auto present=attributes(destination);
        if(f.before&&present&&matches(destination,*f.before))continue;
        if(present&&(!f.after||!matches(destination,*f.after)))fail("A file changed externally during rollback; recovery files retained");
        if(f.before){
            const auto backup=stage/part_name(L"before",i);if(!matches(backup,*f.before))fail("Rollback backup hash mismatch");
            const auto undo=stage/part_name(L"undo",i);if(attributes(undo))remove_exact(undo,*f.before);write_new(undo,read_file(backup,payload_limit));replace_file(destination,undo,present.has_value());
            if(!matches(destination,*f.before))fail("Rollback verification failed");
        }else if(present)remove_exact(destination,*f.after);
    }
    remove_empty_keys(env,journal.created_keys);cleanup_journal(root,journal);
}
bool recover(const Environment& env,const fs::path& root,const std::optional<std::wstring>& portable){
    if(!attributes(root/journal_name))return false;const auto journal=decode_journal(read_file(root/journal_name,state_limit));validate_journal_scope(journal,root,portable);
    if(journal.committed)cleanup_journal(root,journal);else rollback(env,root,journal);return true;
}
struct Transaction {
    const Environment& env;fs::path root,stage;Directories& guard;Journal journal;bool finished=false,recorded=false;
    Transaction(const Environment& environment,const fs::path& directory,Directories& directories,std::vector<PreparedFile> files,std::vector<RegistryEdit> registry,std::vector<std::wstring> keys):env(environment),root(directory),guard(directories){
        journal.directory=root.native();journal.nonce=nonce();journal.registry=std::move(registry);journal.created_keys=std::move(keys);
        for(const auto& f:files)journal.files.push_back(f.edit);stage=stage_path(root,journal);
        if(!CreateDirectoryW(stage.c_str(),nullptr))fail("Cannot create transaction directory",GetLastError());
        try{
            Directories stage_guard(stage,false);
            for(std::size_t i=0;i<files.size();++i){if(files[i].before)write_new(stage/part_name(L"before",i),*files[i].before);if(files[i].after)write_new(stage/part_name(L"after",i),*files[i].after);}
            write_new(stage/L"prepare",encode_journal(journal));replace_file(root/journal_name,stage/L"prepare",false);recorded=true;env.checkpoint(Checkpoint::staged);
        }catch(...){
            if(recorded){try{rollback(env,root,journal);}catch(...){}}
            else {for(std::size_t i=0;i<files.size();++i){if(files[i].before&&attributes(stage/part_name(L"before",i)))DeleteFileW((stage/part_name(L"before",i)).c_str());if(files[i].after&&attributes(stage/part_name(L"after",i)))DeleteFileW((stage/part_name(L"after",i)).c_str());}DeleteFileW((stage/L"prepare").c_str());RemoveDirectoryW(stage.c_str());}
            throw;
        }
    }
    ~Transaction(){if(recorded&&!finished){try{rollback(env,root,journal);}catch(...){}}}
    void apply(RetiredProviders& retired){
        for(std::size_t i=0;i<journal.files.size();++i){const auto& f=journal.files[i];guard.recheck();
            if(f.name==state_filename)continue;
            apply_file(i,retired);if(i==0)env.checkpoint(Checkpoint::first_file);
        }
        for(const auto& r:journal.registry){
            if(r.key==application_key&&r.name==state_value)continue;
            if(query(env,r.key,r.name)!=r.before)fail("Registration changed after installer preflight");put(env,r.key,r.name,r.after);env.checkpoint(Checkpoint::registry_write);
        }
        env.checkpoint(Checkpoint::before_state);
        for(const auto& r:journal.registry)if(r.key==application_key&&r.name==state_value){
            if(query(env,r.key,r.name)!=r.before)fail("Ownership record changed after installer preflight");
            put(env,r.key,r.name,r.after);
        }
        for(std::size_t i=0;i<journal.files.size();++i)if(journal.files[i].name==state_filename)apply_file(i,retired);
    }
    void apply_file(std::size_t i,RetiredProviders& retired){
        const auto& f=journal.files[i];const auto path=root/f.name;const auto present=attributes(path);
        if(f.before){if(!present||!matches(path,*f.before))fail("Owned file changed after installer preflight");}
        else if(present)fail("An unrelated file appeared at the installation path");
        if(f.before==f.after)return;
        if(f.after){if(!matches(stage/part_name(L"after",i),*f.after))fail("Staged payload changed");replace_file(path,stage/part_name(L"after",i),present.has_value(),&retired,f.before?&*f.before:nullptr);if(!matches(path,*f.after))fail("Installed file hash mismatch");}
        else if(f.before)remove_exact(path,*f.before,&retired);
    }
    void commit(){
        auto complete=journal;complete.committed=true;write_new(stage/L"commit",encode_journal(complete));
        try{replace_file(root/journal_name,stage/L"commit",true);}
        catch(...){if(!attributes(root/journal_name)||read_file(root/journal_name,state_limit)!=encode_journal(complete))throw;}
        journal=std::move(complete);finished=true;
        // A committed journal is an idempotent cleanup request on the next
        // invocation. Cleanup failure must never undo an already committed
        // update or terminate its successfully reopened viewer.
        try{cleanup_journal(root,journal);}catch(...){}
    }
    void undo(){if(!finished){rollback(env,root,journal);finished=true;}}
};
struct BoundParent {
    Handle process,ready,proceed;
    explicit BoundParent(const Request& request,const Version& version,bool update,std::wstring_view remover=setup_filename){
        if(request.parent_pid==GetCurrentProcessId())fail("Updater cannot wait for itself");
        process=Handle(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,request.parent_pid));if(!process.valid())fail("Cannot bind the running application",GetLastError());
        FILETIME created{},exit{},kernel{},user{};
        if(!GetProcessTimes(process.h,&created,&exit,&kernel,&user)||filetime(created)!=request.parent_created)fail("Parent process identity changed");
        std::wstring image(32768,L'\0');DWORD n=static_cast<DWORD>(image.size());
        if(!QueryFullProcessImageNameW(process.h,0,image.data(),&n))fail("Cannot inspect the running application",GetLastError());image.resize(n);
        if(!equal_path(canonical_local(fs::path(image)),canonical_local(fs::path(request.target)))||WaitForSingleObject(process.h,0)!=WAIT_TIMEOUT)fail("Parent process is not the requested running executable");
        auto bytes=read_file(canonical_local(fs::path(request.target)),payload_limit);if(sha256(bytes)!=request.expected_sha256)fail("Running executable hash changed");
        auto pe=inspect_pe(bytes);
        if(pe.machine!=cpv::pe_machine||pe.is_dll||pe.subsystem!=2||pe.product_name!=L"Classic Photo Viewer UI"||pe.company_name!=L"matedwq"||pe.original_filename!=(update?viewer_filename:remover)||pe.file_version!=pe.product_version)fail("Parent executable has an unexpected product identity");
        if(update&&pe.file_version>=version)fail("Update must be newer than the running application");
        if(!valid_ready_event(request.ready_event)||!valid_ready_event(request.proceed_event)||request.ready_event==request.proceed_event)fail("Invalid update handshake");
        ready=Handle(OpenEventW(EVENT_MODIFY_STATE,FALSE,request.ready_event.c_str()));proceed=Handle(OpenEventW(SYNCHRONIZE,FALSE,request.proceed_event.c_str()));
        if(!ready.valid()||!proceed.valid())fail("Cannot open update handshake events",GetLastError());
    }
    void wait(){
        if(!SetEvent(ready.h))fail("Cannot acknowledge update readiness",GetLastError());
#ifdef CPV_INSTALL_TESTING
        constexpr DWORD proceed_ms=5000,parent_ms=15000;
#else
        constexpr DWORD proceed_ms=30000,parent_ms=parent_wait_ms;
#endif
        if(WaitForSingleObject(proceed.h,proceed_ms)!=WAIT_OBJECT_0)fail("Update cancelled before application shutdown");
        if(WaitForSingleObject(process.h,parent_ms)!=WAIT_OBJECT_0)fail("The running application did not close in time");
    }
};
struct Launched {
    Handle process;DWORD pid{};bool keep=false;
    Launched()=default;Launched(const Launched&)=delete;Launched& operator=(const Launched&)=delete;
    Launched(Launched&& other) noexcept:process(std::move(other.process)),pid(other.pid),keep(other.keep){}
    Launched& operator=(Launched&& other) noexcept {if(this!=&other){if(process.valid()&&!keep){TerminateProcess(process.h,1);WaitForSingleObject(process.h,5000);}process=std::move(other.process);pid=other.pid;keep=other.keep;}return *this;}
    ~Launched(){if(process.valid()&&!keep){TerminateProcess(process.h,1);WaitForSingleObject(process.h,5000);}}
};
void validate_reopen(const fs::path& target,const std::wstring& photo){
    if(!photo.empty()){
        const bool drive=photo.size()>=3&&((photo[0]>=L'A'&&photo[0]<=L'Z')||(photo[0]>=L'a'&&photo[0]<=L'z'))&&photo[1]==L':'&&(photo[2]==L'\\'||photo[2]==L'/');
        const bool network=photo.size()>4&&photo.starts_with(L"\\\\");
        if(!drive&&!network)fail("The photo to reopen must have an absolute path");
        for(auto c:photo)if(c<L' ')fail("The photo path contains a control character");
    }
    if(quote_argument(target.native()).size()+(photo.empty()?0:1+quote_argument(photo).size())>=32767)fail("The photo path exceeds the Windows command-line limit");
}
std::optional<bool> interactive_window_station(){
    USEROBJECTFLAGS flags{};DWORD bytes=0;const auto station=GetProcessWindowStation();
    if(!station||!GetUserObjectInformationW(station,UOI_FLAGS,&flags,sizeof(flags),&bytes)||bytes!=sizeof(flags)||flags.fReserved)return std::nullopt;
    return (flags.dwFlags&WSF_VISIBLE)!=0;
}
bool requested_window_ready(HWND window){
    // IsWindowVisible includes the desktop ancestor. Service stations have
    // no display surface even when the application has shown its own window.
    // Accept that case only after a successful station query; interactive
    // stations still require effective visibility, and hidden app windows fail.
    const auto interactive=interactive_window_station();
    return interactive.has_value()&&(GetWindowLongPtrW(window,GWL_STYLE)&WS_VISIBLE)!=0&&(!*interactive||IsWindowVisible(window)!=FALSE);
}
Launched launch(const fs::path& target,const std::wstring& photo,UpdateCleanupHandoff* cleanup=nullptr){
    validate_reopen(target,photo);
    std::wstring command=quote_argument(target.native());
    if(cleanup){for(const auto& argument:cleanup->arguments(photo))command+=L" "+quote_argument(argument);}
    else if(!photo.empty())command+=L" "+quote_argument(photo);
    if(command.size()>32760)fail("The viewer cleanup command exceeds the Windows limit");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);startup.dwFlags=STARTF_USESHOWWINDOW;startup.wShowWindow=SW_SHOWMAXIMIZED;PROCESS_INFORMATION process{};
    if(!CreateProcessW(target.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,target.parent_path().c_str(),&startup,&process))fail("Cannot reopen Classic Photo Viewer",GetLastError());
    Handle thread(process.hThread);Launched result;result.process=Handle(process.hProcess);result.pid=process.dwProcessId;
    if(ResumeThread(thread.h)==DWORD(-1))fail("Cannot start the updated viewer thread");
    // main.cpp shows CPVNativeWindow before loading the photo. Waiting for
    // input-idle would incorrectly treat a valid slow decode as launch failure.
    const auto deadline=GetTickCount64()+30000;
    for(;;){
        DWORD exit=0;if(!GetExitCodeProcess(result.process.h,&exit)||exit!=STILL_ACTIVE)fail("The updated viewer exited during initialization");
        struct Window {DWORD pid,thread;bool ready=false;unsigned count=0;std::string detail;} window{result.pid,process.dwThreadId};
        SetLastError(ERROR_SUCCESS);
        EnumThreadWindows(process.dwThreadId,[](HWND hwnd,LPARAM context)->BOOL{
            auto& state=*reinterpret_cast<Window*>(context);DWORD pid=0;const auto thread_id=GetWindowThreadProcessId(hwnd,&pid);
            if(pid!=state.pid||thread_id!=state.thread)return TRUE;
            ++state.count;wchar_t name[64]{};GetClassNameW(hwnd,name,64);const bool visible=IsWindowVisible(hwnd)!=FALSE,owned=GetWindow(hwnd,GW_OWNER)!=nullptr;
            if(state.detail.size()<2048)state.detail+=" [class="+path_diagnostic(name)+", visible="+std::to_string(visible)+", owned="+std::to_string(owned)+", style="+std::to_string(static_cast<std::uintptr_t>(GetWindowLongPtrW(hwnd,GWL_STYLE)))+"]";
            if(!owned&&std::wstring_view(name)==L"CPVNativeWindow"&&requested_window_ready(hwnd)){state.ready=true;return FALSE;}return TRUE;
        },reinterpret_cast<LPARAM>(&window));
        const auto enumeration_error=GetLastError();
        if(window.ready&&(!cleanup||cleanup->ready())){if(!GetExitCodeProcess(result.process.h,&exit)||exit!=STILL_ACTIVE)fail("The updated viewer exited during initialization");return result;}
        if(GetTickCount64()>=deadline){
            auto desktop_name=[](DWORD thread_id){wchar_t name[256]{};DWORD needed=0;const auto desktop=GetThreadDesktop(thread_id);if(!desktop||!GetUserObjectInformationW(desktop,UOI_NAME,name,sizeof(name),&needed))return std::string("unavailable:")+std::to_string(GetLastError());return path_diagnostic(name);};
            DWORD caller_session=DWORD(-1),child_session=DWORD(-1);ProcessIdToSessionId(GetCurrentProcessId(),&caller_session);ProcessIdToSessionId(result.pid,&child_session);
            throw std::runtime_error("The updated viewer did not acknowledge its window and cleanup readiness; pid="+std::to_string(result.pid)+", thread="+std::to_string(process.dwThreadId)+", cleanup_ready="+std::to_string(!cleanup||cleanup->ready())+", enumerated="+std::to_string(window.count)+", enum_error="+std::to_string(enumeration_error)+", idle="+std::to_string(WaitForInputIdle(result.process.h,0))+", caller_session="+std::to_string(caller_session)+", child_session="+std::to_string(child_session)+", caller_desktop="+desktop_name(GetCurrentThreadId())+", child_desktop="+desktop_name(process.dwThreadId)+window.detail);
        }
        if(WaitForSingleObject(result.process.h,25)==WAIT_OBJECT_0)fail("The updated viewer exited during initialization");
    }
}
void validate_package(const Package& package){
    if(package.setup.size()>payload_limit||package.viewer.bytes.size()>payload_limit-package.setup.size())fail("Installer package exceeds its size budget");
    if(package.viewer.filename!=viewer_filename)fail("The viewer payload role is invalid");validate_payload(package.viewer);
    if(package.thumbnail){
        if(package.thumbnail->bytes.size()>payload_limit-package.setup.size()-package.viewer.bytes.size())fail("Installer package exceeds its size budget");
        if(package.thumbnail->filename!=thumbnail_filename||package.thumbnail->version!=package.viewer.version)fail("Thumbnail and viewer payload identities differ");validate_payload(*package.thumbnail);
    }
    if(package.uninstaller){
        const auto& remover=*package.uninstaller;
        if(remover.bytes.size()>payload_limit-package.setup.size()-package.viewer.bytes.size()-(package.thumbnail?package.thumbnail->bytes.size():0))
            fail("Installer package exceeds its size budget");
        if(remover.filename!=uninstall_filename||remover.version!=package.viewer.version)fail("Uninstaller and viewer payload identities differ");
        validate_payload(remover);
    }
#ifndef CPV_INSTALL_TESTING
    else fail("Missing native uninstaller");
#endif
    const auto pe=inspect_pe(package.setup);
    if(pe.file_version!=package.viewer.version||pe.product_version!=package.viewer.version||pe.original_filename!=setup_filename||pe.product_name!=L"Classic Photo Viewer UI"||pe.company_name!=L"matedwq"||pe.subsystem!=2||pe.is_dll)fail("Setup and viewer versions or product identities differ");
}
}

Environment::Environment(fs::path directory,std::wstring prefix):directory_(canonical_local(directory)),registry_prefix_(std::move(prefix)){}
bool elevated() noexcept {
    SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;PSID admins=nullptr;
    if(!AllocateAndInitializeSid(&nt,2,SECURITY_BUILTIN_DOMAIN_RID,DOMAIN_ALIAS_RID_ADMINS,0,0,0,0,0,0,&admins))return false;
    BOOL member=FALSE;const auto ok=CheckTokenMembership(nullptr,admins,&member);FreeSid(admins);return ok&&member;
}
fs::path validate_destination(const fs::path& input){
    auto path=canonical_local(input);
    if(path.native().size()>200||GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)
        fail("Choose a local folder on a fixed drive (200 characters maximum)");
    for(auto current=path;current!=current.root_path();current=current.parent_path()){
        if(attributes(current)){Directories checked(current,false);break;}
    }
    return path;
}
Environment Environment::machine(const fs::path& requested){
    PWSTR raw=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles,KF_FLAG_DEFAULT,nullptr,&raw))||!raw)
        fail("Cannot locate Program Files");
    const fs::path program_files(raw);CoTaskMemFree(raw);
    Environment env(program_files/L"ClassicPhotoViewer",L"");env.machine_=true;
    const auto saved=query(env,application_key,L"InstallDirectory");
    if(saved){
        if(saved->type!=REG_SZ||saved->bytes.size()<4||saved->bytes.size()%sizeof(wchar_t)||saved->bytes.size()>482)
            fail("Invalid machine installation directory");
        std::wstring location(saved->bytes.size()/sizeof(wchar_t),L'\0');
        std::memcpy(location.data(),saved->bytes.data(),saved->bytes.size());
        if(location.back()!=0||location.find(L'\0')!=location.size()-1)fail("Invalid machine installation directory");
        location.pop_back();env.directory_=canonical_local(location);
        if(!requested.empty()&&!equal_path(env.directory_,validate_destination(requested)))
            fail("Uninstall the existing installation before changing its directory");
    }else if(!requested.empty())env.directory_=validate_destination(requested);
    if(equal_path(env.directory_,program_files))fail("Select a dedicated application subfolder");
    return env;
}
bool targets_installation(const Environment& env,const Request& request){
    return !request.target.empty()&&equal_path(canonical_local(request.target),env.directory()/fs::path(viewer_filename));
}
Environment Environment::legacy_user(){
    PWSTR folder=nullptr;const auto status=SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&folder);if(FAILED(status)||!folder)fail("Cannot locate this user's LocalAppData folder");
    fs::path path(folder);CoTaskMemFree(folder);return Environment(path/L"Programs"/L"ClassicPhotoViewer",L"");
}
void Environment::checkpoint(Checkpoint point) const {
#ifdef CPV_INSTALL_TESTING
    if(checkpoint_)checkpoint_(point);
#else
    (void)point;
#endif
}
#ifdef CPV_INSTALL_TESTING
Environment Environment::isolated(const fs::path& directory,std::wstring_view id){
    std::string narrow;for(auto c:id){if(c>127)fail("Invalid isolated test identity");narrow+=static_cast<char>(c);}if(!valid_nonce(narrow))fail("Invalid isolated test identity");
    const auto root=canonical_local(directory);const auto parent=canonical_local(fs::temp_directory_path());
    auto root_text=root.native(),parent_text=parent.native()+L"\\";
    if(root_text.size()<=parent_text.size()||CompareStringOrdinal(root_text.c_str(),static_cast<int>(parent_text.size()),parent_text.c_str(),static_cast<int>(parent_text.size()),TRUE)!=CSTR_EQUAL||root.filename().native()!=L"CPV-Install-Test-"+std::wstring(id))fail("Test installer must use its unique temporary directory");
    return Environment(root,L"Software\\ClassicPhotoViewer.InstallTests\\"+std::wstring(id));
}
#endif
fs::path executable_path(){std::wstring path(32768,L'\0');const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));if(!n||n>=path.size())fail("Cannot locate the executable",GetLastError());path.resize(n);return canonical_local(fs::path(path));}
std::vector<std::uint8_t> read_regular_file(const fs::path& path,std::size_t limit){const auto p=canonical_local(path);Directories directories(p.parent_path(),false);return read_file(p,limit);}
bool has_installation(const Environment& env){if(!attributes(env.directory()))return false;Directories directories(env.directory(),false);return state_at(env).has_value();}
std::optional<InstalledOptions> installed_options(const Environment& env){
    if(!attributes(env.directory()))return std::nullopt;Directories directories(env.directory(),false);const auto state=state_at(env);
    if(!state)return std::nullopt;return InstalledOptions{state->associations,(state->components&thumbnail_component)!=0,owned_associations(*state)};
}
void open_default_apps(){
    if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",L"ms-settings:defaultapps?registeredAppMachine=Classic%20Photo%20Viewer",nullptr,nullptr,SW_SHOWNORMAL))>32)return;
    if(reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",L"ms-settings:defaultapps",nullptr,nullptr,SW_SHOWNORMAL))>32)return;
    IApplicationAssociationRegistrationUI* ui=nullptr;
    const auto created=CoCreateInstance(CLSID_ApplicationAssociationRegistrationUI,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ui));
    if(FAILED(created)||!ui)fail("Open Windows Settings > Apps > Default apps to select Classic Photo Viewer");
    const auto status=ui->LaunchAdvancedAssociationUI(app_registration);ui->Release();if(FAILED(status))fail("Cannot open Windows default-app selection");
}

// Only the original, unelevated Setup talks to the viewer and opens the photo.
// The elevated process owns the filesystem/registry transaction exclusively.
namespace {
// The private download (including downloads made by 0.0.5.1) grants
// access only to the original user and SYSTEM. Give an approving administrator
// read/execute access to a separate verified copy of Setup, never the private
// marker, photograph or original download directory.
struct UpdateWorkerImage {
    fs::path directory=local_appdata()/(L"CPV-Setup-"+widen(nonce()));
    fs::path path=directory/fs::path(setup_filename);
    Directories parent{directory.parent_path(),false};
    std::optional<Directories> guard;
    FileRecord expected;
    Handle lock;
    bool created=false;
    void prepare(std::span<const std::uint8_t> bytes){
        expected=record(std::wstring(setup_filename),bytes);
        LocalSecurity sd(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;OW)(A;OICI;GRGX;;;BA)");
        SECURITY_ATTRIBUTES security{sizeof(security),sd.value,FALSE};
        if(!CreateDirectoryW(directory.c_str(),&security))fail("Cannot prepare machine update folder",GetLastError());
        created=true;
        guard.emplace(directory,false);
        write_new(path,bytes);
        lock=Handle(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!lock.valid()||sha256(read_open_file(lock.h,path,payload_limit))!=expected.hash)
            fail("Cannot verify machine update worker");
    }
    ~UpdateWorkerImage(){
        if(!created)return;
        lock.reset();
        try{if(guard&&attributes(path))remove_exact(path,expected);}catch(...){}
        guard.reset();
        RemoveDirectoryW(directory.c_str());
    }
};
Handle start_machine_worker(const Environment& env,const Request& request,const fs::path& self){
    std::wstring args=request.action==Action::uninstall?L"--uninstall":L"--install";
    args+=L" --quiet";
    if(request.action==Action::install){
        args+=L" --directory "+quote_argument(env.directory().native());
        if(request.selected_formats){
            args+=L" --formats ";
            for(std::size_t i=0;i<request.selected_formats->size();++i)args+=request.selected_formats->test(i)?L'1':L'0';
        }else if(request.associations_selected)args+=request.associations?L" --associations":L" --no-associations";
        if(request.thumbnails)args+=*request.thumbnails?L" --thumbnails":L" --no-thumbnails";
        if(!request.install_session.empty())args+=L" --install-session "+quote_argument(request.install_session);
    }
    SHELLEXECUTEINFOW launch{};launch.cbSize=sizeof(launch);
    launch.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
    launch.lpVerb=L"runas";launch.lpFile=self.c_str();launch.lpParameters=args.c_str();launch.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&launch)||!launch.hProcess)fail("Administrator approval is required to install for all users",GetLastError());
    return Handle(launch.hProcess);
}
bool successful_exit(HANDLE process,DWORD timeout){
    DWORD code=STILL_ACTIVE;
    return WaitForSingleObject(process,timeout)==WAIT_OBJECT_0&&GetExitCodeProcess(process,&code)&&code==0;
}
struct MachineSession {
    Handle prepared,apply,installed,commit,cancel;
    explicit MachineSession(const std::wstring& name,bool owner){
        if(!valid_ready_event(name))fail("Invalid installation session");
        LocalSecurity sd(L"D:P(A;;GA;;;OW)(A;;GA;;;BA)(A;;GA;;;SY)");
        SECURITY_ATTRIBUTES security{sizeof(security),sd.value,FALSE};
        auto event=[&](const wchar_t* suffix){
            const auto key=name+suffix;
            HANDLE h=owner?CreateEventW(&security,TRUE,FALSE,key.c_str()):
                OpenEventW(SYNCHRONIZE|EVENT_MODIFY_STATE,FALSE,key.c_str());
            const auto error=GetLastError();Handle result(h);
            if(!result.valid()||(owner&&error==ERROR_ALREADY_EXISTS))fail("Cannot bind installation session",error);
            return result;
        };
        prepared=event(L".prepared");apply=event(L".apply");installed=event(L".installed");
        commit=event(L".commit");cancel=event(L".cancel");
    }
    void wait_for(HANDLE signal,HANDLE abort,DWORD timeout=90000){
        HANDLE waits[]{abort,signal};
        if(WaitForMultipleObjects(2,waits,FALSE,timeout)!=WAIT_OBJECT_0+1)fail("Installation was cancelled or the other process exited");
    }
    void advance(HANDLE notify,HANDLE wait){
        if(!SetEvent(notify))fail("Cannot signal installation status");
        wait_for(wait,cancel.h);
    }
};
}
bool run_elevated(const Environment& env,const Request& request){
    if(request.quiet||!request.install_session.empty())fail("Quiet setup requires an elevated administrator");
    if(request.action!=Action::install&&request.action!=Action::uninstall)
        fail("Unexpected elevation request");
    // A different administrator may authorize UAC. Keep the legacy profile
    // and default-app decisions in the original user's process.
    Request relay=request;
    std::optional<MachineSession> session;
    if(request.action==Action::install){
        relay.install_session=std::wstring(ready_event_prefix)+widen(nonce());
        session.emplace(relay.install_session,true);
    }
    auto child=start_machine_worker(env,relay,executable_path());
    if(session){
        try{
            session->wait_for(session->prepared.h,child.h);
            if(!SetEvent(session->apply.h))fail("Cannot start installation");
            session->wait_for(session->installed.h,child.h);
            if(!SetEvent(session->commit.h))fail("Cannot commit installation");
        }catch(...){
            SetEvent(session->cancel.h);
            WaitForSingleObject(child.h,60000);
            throw;
        }
    }
    // The self-uninstaller waits for the installed image to close.
    if(request.action==Action::uninstall&&equal_path(executable_path(),env.directory()/setup_filename))return false;
    if(!successful_exit(child.h,INFINITE))fail("Setup could not complete the all-users operation. Check folder permissions and close programs using the installation.");
    return true;
}

void retire_legacy_install(const Environment& legacy,const Package& package){
    if(legacy.machine_scope()||!legacy.registry_prefix().empty())fail("Wrong migration scope");
    const auto previous=state_at(legacy);
    if(!previous||previous->schema!=1||previous->version!=Version{0,0,5,1})return;
    Request remove;remove.action=Action::uninstall;remove.quiet=true;
    execute(legacy,package,remove);
}

Result apply_installed_update(const Environment& machine,const Environment& legacy,const Package& package,const Request& request){
    if(request.action!=Action::apply_update||!machine.machine_scope())fail("Invalid installed update");
    validate_package(package);
    const bool migrating=targets_installation(legacy,request);
    const auto& source=migrating?legacy:machine;
    if(!targets_installation(source,request))fail("Unexpected installed viewer location");
    const auto previous=state_at(source);
    if(!previous||previous->files.front().hash!=request.expected_sha256||previous->version>=package.viewer.version)
        fail("Installed update requires an unchanged older owned viewer");
    if(migrating&&(previous->schema!=1||previous->version!=Version{0,0,5,1}||has_installation(machine)))
        fail("Open the installed machine copy to update it");
    auto target=machine.directory()/viewer_filename;
    validate_reopen(target,request.reopen);
    BoundParent parent(request,package.viewer.version,true);
    StagingProof staging(request,package.setup);
    UpdateCleanupHandoff cleanup(request);
    Request install;install.action=Action::install;
    install.install_session=std::wstring(ready_event_prefix)+widen(nonce());
    if(migrating){install.selected_formats=owned_associations(*previous);install.thumbnails=false;}
    MachineSession session(install.install_session,true);
    UpdateWorkerImage image;
    image.prepare(package.setup);
    auto worker=start_machine_worker(machine,install,image.path);
    bool closed=false;
    try{
        session.wait_for(session.prepared.h,worker.h);
        parent.wait();closed=true;
        if(!SetEvent(session.apply.h))fail("Cannot start installation");
        session.wait_for(session.installed.h,worker.h);
        if(!matches(target,record(std::wstring(viewer_filename),package.viewer.bytes)))fail("Installed viewer identity mismatch");
        auto viewer=launch(target,request.reopen,&cleanup);
        if(!SetEvent(session.commit.h)||!successful_exit(worker.h,60000))fail("The machine installation did not commit");
        viewer.keep=true;
        Result result;result.installed=true;result.changed=true;result.target=target;result.relaunched_pid=viewer.pid;
        result.cleanup_deferred=cleanup.commit();
        if(migrating)try{retire_legacy_install(legacy,package);}catch(...){result.preserved.push_back(legacy.directory().native());}
        return result;
    }catch(const std::exception& error){
        SetEvent(session.cancel.h);
        const bool stopped=WaitForSingleObject(worker.h,60000)==WAIT_OBJECT_0;
        if(closed){
            if(stopped){
                try{if(matches(request.target,previous->files.front())){auto original=launch(request.target,request.reopen);original.keep=true;}}catch(...){}
            }
            throw AfterShutdownError(error.what());
        }
        throw;
    }
}

// Setup supplies a validated package. The small standalone worker can
// only remove its own machine installation and has no install payload.
static Result transact(const Environment& env,const Package* package,const Version& version,const Request& request){
    if(!package&&(request.action!=Action::uninstall_worker||!env.machine_scope()))fail("Invalid uninstaller request");
    if(request.action==Action::default_apps){open_default_apps();return {};}
    if(request.action==Action::interactive)fail("Installer action was not selected");
    if(request.action!=Action::install&&(request.thumbnails.has_value()||request.associations_selected||request.selected_formats.has_value()))fail("Component selection is permitted only by Install / manage");
    const bool update=request.action==Action::apply_update;
    const bool uninstall=request.action==Action::uninstall||request.action==Action::uninstall_worker;
    const bool bound=update||request.action==Action::uninstall_worker;
    std::unique_ptr<StagingProof> staging;
    if(update){
#ifdef CPV_INSTALL_TESTING
        // Function-level transaction tests use a private registry/root and a
        // test executable. The actual setup CLI is separately exercised with
        // a real private downloaded-package directory and production engine.
        if(env.registry_prefix().empty())
#endif
        staging=std::make_unique<StagingProof>(request,package->setup);
    }
    const auto target=update?canonical_local(fs::path(request.target)):env.directory()/fs::path(viewer_filename);
    const auto root=target.parent_path();const bool installed_path=equal_path(root,env.directory())&&target.filename()==fs::path(viewer_filename);
    if(!update&&!installed_path)fail("Unexpected installation destination");
    const auto remover=package?setup_filename:uninstall_filename;
    if(request.action==Action::uninstall_worker&&!equal_path(canonical_local(fs::path(request.target)),env.directory()/remover))fail("Unexpected uninstaller parent");
    validate_reopen(target,request.reopen);
    const bool machine=env.machine_scope()&&installed_path;
    if(machine&&update)fail("Installed updates require the launch coordinator");
    if(!env.machine_scope()&&env.registry_prefix().empty()&&!uninstall)
        fail("Legacy installation is read-only except for removal");
    if(machine&&!elevated())fail("Administrator privileges are required for all-users installation");
    Mutex lock(root,machine);
    if(machine){
        const auto current=Environment::machine(root);
        if(!equal_path(current.directory(),root))fail("Installation directory changed");
        if(!query(env,application_key,state_value)&&!attributes(root/fs::path(state_filename))&&!attributes(root/journal_name)&&attributes(root)&&!fs::is_empty(root))
            fail("Select an empty installation folder");
    }
    Directories directories(root,!update&&!uninstall,machine);
    Result result;result.target=target;
    const std::optional<std::wstring> portable=installed_path?std::nullopt:std::optional<std::wstring>(target.filename().native());
    if(bound&&attributes(root/journal_name))fail("Run Setup again to recover an interrupted installation");
    result.recovered=recover(env,root,portable);
    std::optional<State> previous;
    if(installed_path)previous=state_at(env);
    else if(attributes(root/fs::path(state_filename)))fail("An installation manifest exists outside the supported installation directory");
    if(uninstall&&!previous)fail("No owned installation is present");
    if(update&&installed_path&&!previous)fail("Installed update has no ownership manifest");
    if(machine&&!previous&&query(env,application_key,L"InstallOwner"))
        fail("Machine installation ownership record is missing");
    std::optional<MachineSession> session;
    if(!request.install_session.empty()){
        if(!machine||request.action!=Action::install||!request.quiet)fail("Invalid machine transaction");
        session.emplace(request.install_session,false);
    }
    if(previous&&version<previous->version)fail("Installer refuses to downgrade an owned installation");
    if(!package&&(previous->schema!=3||previous->files[1].hash!=request.expected_sha256||previous->version!=version))
        fail("The running uninstaller does not match this installation");
    std::unique_ptr<BoundParent> parent;if(bound)parent=std::make_unique<BoundParent>(request,version,update,remover);
    std::vector<PreparedFile> files;std::vector<RegistryEdit> edits;std::vector<std::wstring> created_keys;
    if(portable){
        if(!safe_leaf(target.filename().native())||!equal_path(target.extension(),fs::path(L".exe")))fail("Portable update target must be an executable");
        auto file=file_edit(root,target.filename().native(),std::vector<std::uint8_t>(package->viewer.bytes.begin(),package->viewer.bytes.end()));
        if(!file.edit.before||file.edit.before->hash!=request.expected_sha256)fail("Portable executable changed after identity validation");files.push_back(std::move(file));
    }else if(uninstall){
        for(const auto& owned:previous->files){
            if(!attributes(root/owned.name))continue;
            if(!matches(root/owned.name,owned)){result.preserved.push_back(owned.name);continue;}
            files.push_back(file_edit(root,owned.name,std::nullopt));
        }
        for(const auto& owned:previous->registry){auto current=query(env,owned.key,owned.name);if(current==owned.data)edits.push_back({owned.key,owned.name,current,std::nullopt});else if(current)result.preserved.push_back(owned.key+L"\\"+owned.name);}
        if(previous->schema==3)
            edits.push_back({application_key,state_value,RegistryData{REG_BINARY,encode_state(*previous)},std::nullopt});
    }else{
        State next;next.directory=root.native();next.owner=previous?previous->owner:nonce();next.version=version;
        const auto selected=resolve_associations(request.associations,request.associations_selected,
            request.selected_formats,previous?std::optional{owned_associations(*previous)}:std::nullopt);
        next.associations=selected.any();
        const bool thumbnails=request.thumbnails.value_or(previous?(previous->components&thumbnail_component)!=0:package->thumbnail.has_value());
        if(thumbnails&&!package->thumbnail)fail("The selected thumbnail component is absent from this setup");
        if(thumbnails){
            const auto eligible=thumbnail_extensions(true);if(eligible.empty())fail("No thumbnail formats are qualified in this build");next.components|=thumbnail_component;
            if((!previous||!(previous->components&thumbnail_component))&&key_exists(env,thumbnail_class_key()))fail("The thumbnail provider class belongs to an existing registration");
            for(const auto& extension:eligible){
                const auto key=thumbnail_key(extension);const auto current=query(env,key,L"");std::optional<RegistryData> prior;
                if(previous){auto it=std::find_if(previous->registry.begin(),previous->registry.end(),[&](const auto& r){return r.key==key&&r.name.empty();});if(it!=previous->registry.end())prior=it->data;}
                if(current&&(current!=prior||current!=string_value(thumbnail_clsid))){result.skipped_thumbnails.push_back(extension);continue;}
                next.thumbnail_extensions.push_back(extension);
            }
        }
        // Only isolated legacy fixtures build an old-style installation.
        if(package->uninstaller)next.schema=3;
        const auto removal=package->uninstaller?package->uninstaller->bytes:package->setup;
        next.files={record(std::wstring(viewer_filename),package->viewer.bytes),record(std::wstring(next.schema==3?uninstall_filename:setup_filename),removal)};
        if(thumbnails)next.files.push_back(record(std::wstring(thumbnail_filename),package->thumbnail->bytes));
        next.registry=registration(root,next.version,next.owner,next.associations,next.components,next.thumbnail_extensions,next.schema,selected);
        for(std::size_t i=0;i<next.files.size();++i){const auto& desired=next.files[i];const auto bytes=i==0?package->viewer.bytes:i==1?removal:package->thumbnail->bytes;auto file=file_edit(root,desired.name,std::vector<std::uint8_t>(bytes.begin(),bytes.end()));
            if(file.edit.before){
                if(!previous)fail("An existing file is not owned by this installation");
                const auto prior=std::find_if(previous->files.begin(),previous->files.end(),[&](const auto& f){return f.name==desired.name;});
                if(prior==previous->files.end()||*file.edit.before!=*prior)fail("An existing file is not owned by this installation or has changed");
            }
            files.push_back(std::move(file));
        }
        if(previous)for(const auto& owned:previous->files)if(std::none_of(next.files.begin(),next.files.end(),[&](const auto& f){return f.name==owned.name;})){
            if(!attributes(root/owned.name))continue;if(!matches(root/owned.name,owned)){result.preserved.push_back(owned.name);continue;}
            files.push_back(file_edit(root,owned.name,std::nullopt));
        }
        for(const auto& desired:next.registry){
            auto current=query(env,desired.key,desired.name);std::optional<RegistryData> prior;
            if(previous){auto it=std::find_if(previous->registry.begin(),previous->registry.end(),[&](const auto& v){return registry_identity(v,desired);});if(it!=previous->registry.end())prior=it->data;}
            if(current&&current!=prior)fail("Existing registration belongs to another application or was changed externally");
            edits.push_back({desired.key,desired.name,current,desired.data});
        }
        if(previous)for(const auto& owned:previous->registry)if(std::none_of(next.registry.begin(),next.registry.end(),[&](const auto& r){return registry_identity(r,owned);})){
            const auto current=query(env,owned.key,owned.name);if(current==owned.data)edits.push_back({owned.key,owned.name,current,std::nullopt});else if(current)result.preserved.push_back(owned.key+L"\\"+owned.name);
        }
        std::set<std::wstring> allowed_keys;
        for(const auto& r:next.registry){allowed_keys.insert(r.key);for(std::size_t p=r.key.find(L'\\',9);p!=std::wstring::npos;p=r.key.find(L'\\',p+1))allowed_keys.insert(r.key.substr(0,p));}
        if(previous)for(const auto& key:previous->created_keys)if(allowed_keys.contains(key))next.created_keys.push_back(key);
        created_keys=missing_keys(env,edits);next.created_keys.insert(next.created_keys.end(),created_keys.begin(),created_keys.end());std::sort(next.created_keys.begin(),next.created_keys.end());next.created_keys.erase(std::unique(next.created_keys.begin(),next.created_keys.end()),next.created_keys.end());
        if(next.schema==3){
            std::optional<RegistryData> before;
            if(previous&&previous->schema==3)before=RegistryData{REG_BINARY,encode_state(*previous)};
            edits.push_back({application_key,state_value,std::move(before),RegistryData{REG_BINARY,encode_state(next)}});
        }else files.push_back(file_edit(root,std::wstring(state_filename),encode_state(next)));
    }
    if(previous&&previous->schema<3&&(uninstall||package->uninstaller)){
        auto legacy=file_edit(root,std::wstring(state_filename),std::nullopt);
        if(!legacy.before||decode_state(*legacy.before)!=*previous)fail("Legacy ownership state changed");
        files.push_back(std::move(legacy));
    }
    std::unique_ptr<UpdateCleanupHandoff> cleanup;if(staging)cleanup=std::make_unique<UpdateCleanupHandoff>(request);
    RetiredProviders retired(machine);
    Transaction transaction(env,root,directories,std::move(files),std::move(edits),std::move(created_keys));bool parent_closed=false;
    try{
        if(parent){parent->wait();parent_closed=true;}
        if(session)session->advance(session->prepared.h,session->apply.h);
        transaction.apply(retired);Launched viewer;
        if(session)session->advance(session->installed.h,session->commit.h);
        if(update){env.checkpoint(Checkpoint::before_launch);viewer=launch(target,request.reopen,cleanup.get());env.checkpoint(Checkpoint::launched);}
        transaction.commit();if(update){viewer.keep=true;result.relaunched_pid=viewer.pid;if(cleanup)result.cleanup_deferred=cleanup->commit();}
        result.installed=!portable&&!uninstall;result.changed=true;
        if(previous&&!portable){
            if(machine)cleanup_old_providers(root,*previous,retired);
            remove_empty_keys(env,previous->created_keys);
        }
        if(!portable)SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
    }catch(const std::exception& error){
        std::string message=error.what();bool rolled_back=false;
        try{transaction.undo();rolled_back=true;}catch(const std::exception& undo){message+="; rollback retained recovery files: ";message+=undo.what();}
        if(update&&parent_closed&&rolled_back){try{auto old=launch(target,request.reopen);old.keep=true;}catch(const std::exception& reopen){message+="; previous viewer could not reopen: ";message+=reopen.what();}}
        if(parent_closed)throw AfterShutdownError(message);
        throw std::runtime_error(message);
    }
    result.provider_pending=retired.finish();
    if(uninstall){directories.held.clear();RemoveDirectoryW(root.c_str());}
    if(request.choose_defaults&&!portable&&!uninstall){auto state=state_at(env);if(state&&state->associations)open_default_apps();}
    return result;
}

Result execute(const Environment& env,const Package& package,const Request& request){
    validate_package(package);
    if(request.action==Action::verify_package)return {};
    return transact(env,&package,package.viewer.version,request);
}
Result execute_uninstall_worker(const Environment& env,const Request& request){
    const auto bytes=read_regular_file(executable_path());
    const auto version=inspect_pe(bytes).file_version;
    validate_payload({bytes,request.expected_sha256,version,uninstall_filename});
    return transact(env,nullptr,version,request);
}
static fs::path worker_parent(bool compact){
    if(!compact)return local_appdata()/L"Temp";
    PWSTR raw=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramData,KF_FLAG_DEFAULT,nullptr,&raw))||!raw)
        fail("Cannot locate temporary uninstall directory");
    fs::path path(raw);CoTaskMemFree(raw);return canonical_local(path);
}
bool handoff_uninstall(const Environment& env,const Request& request){
    if(request.action!=Action::uninstall)return false;
    const auto self=executable_path();
    const auto name=self.filename()==uninstall_filename?uninstall_filename:setup_filename;
    const auto installed=env.directory()/name;
    if(!equal_path(self,installed))return false;
    auto bytes=read_regular_file(self);const auto hash=sha256(bytes);auto id=nonce();
    const bool compact=name==uninstall_filename;
    auto temporary=worker_parent(compact);
    Directories temporary_guard(temporary,true);temporary/=L"CPV-Uninstall-"+widen(id);
    if(env.machine_scope()){
        LocalSecurity sd(L"O:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)");
        SECURITY_ATTRIBUTES security{sizeof(security),sd.value,FALSE};
        if(!CreateDirectoryW(temporary.c_str(),&security))fail("Cannot create protected uninstall directory",GetLastError());
    }else if(!CreateDirectoryW(temporary.c_str(),nullptr))fail("Cannot create temporary uninstaller",GetLastError());
    Directories worker_guard(temporary,false,compact,env.machine_scope());
    const auto worker=temporary/name;write_new(worker,bytes);
    Handle locked(CreateFileW(worker.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!locked.valid()||sha256(read_open_file(locked.h,worker,payload_limit))!=hash)fail("Cannot verify temporary uninstaller");
    const auto ready_name=std::wstring(ready_event_prefix)+widen(nonce()),proceed_name=std::wstring(ready_event_prefix)+widen(nonce());
    Handle ready(CreateEventW(nullptr,TRUE,FALSE,ready_name.c_str())),proceed(CreateEventW(nullptr,TRUE,FALSE,proceed_name.c_str()));if(!ready.valid()||!proceed.valid())fail("Cannot create uninstall handoff",GetLastError());
    FILETIME created{},exit{},kernel{},user{};if(!GetProcessTimes(GetCurrentProcess(),&created,&exit,&kernel,&user))fail("Cannot bind uninstaller process");
    std::wstring command=quote_argument(worker.native())+L" --uninstall-worker --target "+quote_argument(installed.native())+L" --parent-pid "+std::to_wstring(GetCurrentProcessId())+L" --parent-created "+std::to_wstring(filetime(created))+L" --expected-sha256 "+widen(hash)+L" --ready-event "+quote_argument(ready_name)+L" --proceed-event "+quote_argument(proceed_name);
    if(request.quiet)command+=L" --quiet";
#ifdef CPV_INSTALL_TESTING
    if(!env.registry_prefix().empty())command+=L" --fixture-nonce "+quote_argument(env.directory().filename().native().substr(std::wstring_view(L"CPV-Install-Test-").size()));
#endif
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};
    if(!CreateProcessW(worker.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,temporary.c_str(),&startup,&process))fail("Cannot start temporary uninstaller",GetLastError());
    Handle child(process.hProcess),thread(process.hThread);HANDLE waits[]={ready.h,child.h};
    if(WaitForMultipleObjects(2,waits,FALSE,30000)!=WAIT_OBJECT_0)fail("Temporary uninstaller rejected the handoff");
    FILETIME child_created{},child_exit{},child_kernel{},child_user{};
    if(!GetProcessTimes(child.h,&child_created,&child_exit,&child_kernel,&child_user))fail("Cannot identify temporary uninstaller process",GetLastError());
    if(!SetEvent(proceed.h))fail("Cannot complete uninstall handoff",GetLastError());
    std::fprintf(stderr,"UNINSTALL_WORKER %lu %llu %s\n",static_cast<unsigned long>(process.dwProcessId),static_cast<unsigned long long>(filetime(child_created)),id.c_str());std::fflush(stderr);return true;
}
bool cleanup_uninstall_worker(const Request& request) noexcept {
    const char* stage="validate_worker";
    try{
        if(request.action!=Action::uninstall_worker)return true;
        const auto self=executable_path(),directory=self.parent_path();
        const auto name=directory.filename().native();const std::wstring prefix=L"CPV-Uninstall-";
        if((self.filename()!=setup_filename&&self.filename()!=uninstall_filename)||!name.starts_with(prefix))return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);
        std::string id;for(auto c:std::wstring_view(name).substr(prefix.size())){if(c>127)return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);id+=static_cast<char>(c);}if(!valid_nonce(id))return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);
        const bool compact=self.filename()==uninstall_filename;
        if(!equal_path(directory.parent_path(),worker_parent(compact)))return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);
        Directories guard(directory,false,compact);
        stage="open_worker_delete_handle";
        Handle file(CreateFileW(self.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));if(!file.valid())return cleanup_failure("uninstall",stage,GetLastError());
        BY_HANDLE_FILE_INFORMATION info{};if(!GetFileInformationByHandle(file.h,&info))return cleanup_failure("uninstall",stage,GetLastError());
        if(info.nNumberOfLinks!=1||(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!equal_path(self,fs::path(final_name(file.h))))return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);
        if(sha256(read_open_file(file.h,self,payload_limit))!=request.expected_sha256)return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);
        stage="leave_current_directory";leave_cleanup_directory(directory);
        stage="unlink_worker";
        if(!unlink_image(file.h)){
            // The compact worker is in a nonce directory held under verified
            // machine ACLs. Never schedule deletion in a user-writable Temp.
            if(!compact)return cleanup_failure("uninstall",stage,GetLastError());
            if(!MoveFileExW(self.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT)||
               !MoveFileExW(directory.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT))
                return cleanup_failure("uninstall","schedule_worker_cleanup",GetLastError());
            cleanup_trace("uninstall","worker_cleanup_on_restart");return true;
        }
        file.reset();if(attributes(self))return cleanup_failure("uninstall",stage,ERROR_FILE_EXISTS);
        guard.held.clear();stage="remove_empty_directory";
        if(RemoveDirectoryW(directory.c_str())){cleanup_trace("uninstall","complete");return true;}
        const auto error=GetLastError();if(error==ERROR_DIR_NOT_EMPTY){cleanup_trace("uninstall","unrelated_entries_preserved",error);return true;}
        return cleanup_failure("uninstall",stage,error);
    }catch(const std::exception& error){return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA,error.what());}
    catch(...){return cleanup_failure("uninstall",stage,ERROR_INVALID_DATA);}
}
bool cleanup_update_staging(const Request& request) noexcept {
    const char* stage="validate_staging";
    try{
        if(request.action!=Action::apply_update)return true;
        auto bytes=read_regular_file(executable_path());StagingProof proof(request,bytes);
        proof.setup_file.reset();proof.marker_file.reset();
        stage="open_delete_handles";
        Handle setup(CreateFileW(proof.setup.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!setup.valid())return cleanup_failure("update",stage,GetLastError());
        Handle marker(CreateFileW(proof.marker.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
        if(!marker.valid())return cleanup_failure("update",stage,GetLastError());
        stage="revalidate_files";
        if(sha256(read_open_file(setup.h,proof.setup,payload_limit))!=request.setup_sha256)return cleanup_failure("update",stage,ERROR_INVALID_DATA);
        const auto marker_bytes=read_open_file(marker.h,proof.marker,1024);if(std::string(marker_bytes.begin(),marker_bytes.end())!=staging_marker(request.staging_token,request.setup_sha256))return cleanup_failure("update",stage,ERROR_INVALID_DATA);
        stage="leave_current_directory";leave_cleanup_directory(proof.directory);
        struct Disposition {DWORD flags;} disposition{0x1|0x2};
        stage="unlink_setup";
        if(!SetFileInformationByHandle(setup.h,static_cast<FILE_INFO_BY_HANDLE_CLASS>(21),&disposition,sizeof(disposition)))return cleanup_failure("update",stage,GetLastError());
        setup.reset();
        stage="delete_marker";
        FILE_DISPOSITION_INFO remove{TRUE};if(!SetFileInformationByHandle(marker.h,FileDispositionInfo,&remove,sizeof(remove)))return cleanup_failure("update",stage,GetLastError());marker.reset();
        stage="confirm_file_removal";
        if(attributes(proof.setup)||attributes(proof.marker))return cleanup_failure("update",stage,ERROR_FILE_EXISTS);
        proof.directory_security.reset();proof.directories.held.clear();
        // The directory is removed only when empty. No wildcard, recursion,
        // arbitrary path or removal of another downloaded file is permitted.
        stage="remove_empty_directory";
        if(RemoveDirectoryW(proof.directory.c_str())){cleanup_trace("update","complete");return true;}
        const auto error=GetLastError();if(error==ERROR_DIR_NOT_EMPTY){cleanup_trace("update","unrelated_entries_preserved",error);return true;}
        return cleanup_failure("update",stage,error);
    }catch(const std::exception& error){return cleanup_failure("update",stage,ERROR_INVALID_DATA,error.what());}
    catch(...){return cleanup_failure("update",stage,ERROR_INVALID_DATA);}
}
}
#endif
