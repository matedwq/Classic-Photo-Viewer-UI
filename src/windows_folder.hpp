#pragma once
#include "format_registry.hpp"
#include <windows.h>
#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace cpv::folder {
namespace fs=std::filesystem;
inline bool supportedExtension(std::wstring_view name){
    const auto dot=name.rfind(L'.');
    if(!dot||dot==std::wstring_view::npos)return false;
    return registered_extension(name.substr(dot))||
        (dot>4&&((name.size()==dot+3&&!_wcsnicmp(name.data()+dot-4,L".xcf.gz",7))||
                 (name.size()==dot+4&&!_wcsnicmp(name.data()+dot-4,L".xcf.bz2",8))))||
        (dot>4&&name.size()==dot+3&&!_wcsnicmp(name.data()+dot-4,L".nii.gz",7));
}
using Names=std::vector<std::wstring>;
inline int compare(const std::wstring& a,const std::wstring& b) noexcept{
    return CompareStringOrdinal(a.c_str(),int(a.size()),b.c_str(),int(b.size()),TRUE);
}
inline bool less(const std::wstring& a,const std::wstring& b) noexcept{
    const auto cmp=compare(a,b);
    return cmp==CSTR_LESS_THAN||(cmp==CSTR_EQUAL&&a<b);
}

// Own the names while load() runs, even if a nested window message changes
// folders. Never include the current file in the cycle.
class Neighbours {
    std::shared_ptr<const Names> names_;
    std::size_t origin_{};
    bool forward_{};
public:
    Neighbours()=default;
    Neighbours(std::shared_ptr<const Names> names,const std::wstring& name,int delta,
               std::size_t hint=std::size_t(-1)):forward_(delta==1){
        if(!names||names->size()<2)return;
        if(hint<names->size()&&(*names)[hint]==name){
            origin_=hint;
            names_=std::move(names);
            return;
        }
        auto it=std::lower_bound(names->begin(),names->end(),name,less);
        if(it==names->end()||*it!=name){
            it=std::lower_bound(names->begin(),names->end(),name,[](const auto& a,const auto& b){
                return compare(a,b)==CSTR_LESS_THAN;
            });
            if(it==names->end()||compare(*it,name)!=CSTR_EQUAL)return;
        }
        origin_=std::size_t(it-names->begin());
        names_=std::move(names);
    }
    std::size_t size()const noexcept{return names_?names_->size()-1:0;}
    std::size_t position(std::size_t i)const{
        const auto n=names_->size();
        return (origin_+(forward_?i+1:n-1-i))%n;
    }
    const std::wstring& operator[](std::size_t i)const{return (*names_)[position(i)];}
};

// Used only on the window thread. Keep one short-lived list of names, no
// decoded files. A change notification is armed BEFORE enumeration so that
// changes during the scan also prevent reuse. Unsupported shares, large
// lists and failed watches always fall back to a fresh directory scan.
class Index {
    fs::path directory_;
    std::shared_ptr<const Names> names_;
    HANDLE watch_=INVALID_HANDLE_VALUE;
    ULONGLONG started_{};
    std::size_t hint_=std::size_t(-1);
    bool current()const noexcept{
        return watch_!=INVALID_HANDLE_VALUE&&GetTickCount64()-started_<5000&&
               WaitForSingleObject(watch_,0)==WAIT_TIMEOUT;
    }
public:
    Index()=default;
    Index(const Index&)=delete;
    Index& operator=(const Index&)=delete;
    ~Index(){clear();}
    void clear()noexcept{
        if(watch_!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(watch_);
        watch_=INVALID_HANDLE_VALUE;
        directory_.clear();
        names_.reset();
        hint_=std::size_t(-1);
    }
    Neighbours select(const fs::path& dir,const std::wstring& name,int delta){
        if(names_&&dir==directory_&&current()){
            // A normal next/previous step lands on the previous selection.
            // Skipped files or case changes fall back to the ordinal search.
            Neighbours result(names_,name,delta,hint_);
            if(result.size()){hint_=result.position(0);return result;}
        }
        clear();
        const auto root=dir.root_path();
        if(root.native().size()==3&&GetDriveTypeW(root.c_str())==DRIVE_FIXED&&supportedExtension(name)){
            started_=GetTickCount64();
            watch_=FindFirstChangeNotificationW(dir.c_str(),FALSE,
                FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_ATTRIBUTES);
        }
        const auto pattern=dir/L"*";
        WIN32_FIND_DATAW fd{};
        HANDLE h=FindFirstFileExW(pattern.c_str(),FindExInfoBasic,&fd,FindExSearchNameMatch,
                                  nullptr,FIND_FIRST_EX_LARGE_FETCH);
        if(h==INVALID_HANDLE_VALUE)h=FindFirstFileW(pattern.c_str(),&fd);
        if(h==INVALID_HANDLE_VALUE){clear();return {};}
        struct Guard {HANDLE h;~Guard(){FindClose(h);}} guard{h};
        auto names=std::make_shared<Names>();
        std::size_t units=0;
        do{
            if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
            std::wstring_view candidate=fd.cFileName;
            if(supportedExtension(candidate)||candidate==name){
                names->emplace_back(candidate);
                units+=candidate.size();
            }
        }while(FindNextFileW(h,&fd));
        if(GetLastError()!=ERROR_NO_MORE_FILES){clear();return {};}
        if(!std::is_sorted(names->begin(),names->end(),less))
            std::sort(names->begin(),names->end(),less);
        if(names->size()<=32768&&units<=1024*1024&&current()){
            directory_=dir;
            names_=names;
        }else clear();
        Neighbours result(std::move(names),name,delta);
        if(names_&&result.size())hint_=result.position(0);
        return result;
    }
};
}
