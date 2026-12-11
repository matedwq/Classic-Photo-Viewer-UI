#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#include "read_only_input.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <atomic>
using namespace cpv;
namespace fs=std::filesystem;
void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
void write(const fs::path& p,std::span<const std::uint8_t> b){
    std::ofstream f(p,std::ios::binary|std::ios::trunc);
    if(!f||(!b.empty()&&!f.write(reinterpret_cast<const char*>(b.data()),b.size())))throw std::runtime_error("fixture write");
}
bool equal(const FileChecksums& a,const FileChecksums& b){
    return a.bytes==b.bytes&&a.crc32==b.crc32&&a.md5==b.md5&&a.sha1==b.sha1&&a.sha256==b.sha256&&a.sha512==b.sha512;
}
int main(){try{
    auto dir=fs::temp_directory_path()/(L"cpv-checksum-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    require(fs::create_directory(dir),"fixture directory");
    struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{dir};
    auto file=dir/L"photo.bin",empty=dir/L"empty.bin",missing=dir/L"missing.bin";
    std::vector<std::uint8_t> pattern(checksum_read_chunk+17);
    for(std::size_t i=0;i<pattern.size();++i)pattern[i]=static_cast<std::uint8_t>(i*73+i/11);
    write(file,pattern);write(empty,{});
    FileSnapshot snap;auto bytes=read_image_bytes(file,image_input_limit,&snap);
    require(bytes==pattern&&snap==snapshot_file(file),"snapshot from loaded bytes");
    ChecksumStream expected;expected.update(pattern);
    std::uint64_t last=0;unsigned calls=0;bool lock_checked=false;
    auto q=checksum_file(file,snap,{},[&](auto done,auto total){
        require(total==pattern.size()&&done>=last&&done<=total,"progress");
        if(!calls++)require(done==0,"initial progress");
        if(!lock_checked){
            HANDLE h=CreateFileW(file.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
            DWORD err=GetLastError();if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);
            require(h==INVALID_HANDLE_VALUE&&err==ERROR_SHARING_VIOLATION,"deny write during hashing");
            require(!DeleteFileW(file.c_str()),"deny delete during hashing");lock_checked=true;
        }
        last=done;return true;
    });
    require(q.status==ChecksumStatus::success&&q.values&&equal(*q.values,expected.digest())&&last==snap.size&&calls==3,"file checksum");
    require(snapshot_file(file)==snap&&read_image_bytes(file)==pattern,"source unchanged");
    auto e=checksum_file(empty,snapshot_file(empty));
    require(e.status==ChecksumStatus::success&&e.values&&equal(*e.values,ChecksumStream{}.digest()),"empty checksum");
    auto reject=[](const FileChecksumResult& r,ChecksumStatus status){require(r.status==status&&!r.values,"failure must not publish checksum");};
    reject(checksum_file(file,snap,{},[](auto done,auto){return done==0;}),ChecksumStatus::cancelled);
    std::stop_source stop;stop.request_stop();
    reject(checksum_file(file,snap,stop.get_token()),ChecksumStatus::cancelled);
    std::stop_source finalStop;
    reject(checksum_file(file,snap,finalStop.get_token(),[&](auto done,auto total){if(done==total)finalStop.request_stop();return true;}),ChecksumStatus::cancelled);
    reject(checksum_file(missing,snap),ChecksumStatus::source_changed);
    reject(checksum_file(dir,snap),ChecksumStatus::io_error);
    auto renamed=dir/L"old.bin";fs::rename(file,renamed);write(file,pattern);
    reject(checksum_file(file,snap),ChecksumStatus::source_changed);
    snap=snapshot_file(file);write(file,std::span<const std::uint8_t>(pattern).first(1));
    reject(checksum_file(file,snap),ChecksumStatus::source_changed);
    write(file,pattern);snap=snapshot_file(file);
    HANDLE h=CreateFileW(file.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    require(h!=INVALID_HANDLE_VALUE,"fixture writer");
    auto blocked=checksum_file(file,snap);CloseHandle(h);reject(blocked,ChecksumStatus::io_error);
    // Same-size change with an explicitly distinct last-write time.
    pattern[0]^=1;write(file,pattern);
    h=CreateFileW(file.c_str(),FILE_WRITE_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    require(h!=INVALID_HANDLE_VALUE,"fixture timestamp");
    ULARGE_INTEGER time{};time.QuadPart=snap.modified+20000000ull;
    FILETIME modified{time.LowPart,time.HighPart};BOOL changed=SetFileTime(h,nullptr,nullptr,&modified);CloseHandle(h);
    require(changed,"fixture timestamp update");reject(checksum_file(file,snap),ChecksumStatus::source_changed);
    // Real >4GiB file size and bounded cancellation, without hashing 4GiB.
    auto large=dir/L"large.bin";write(large,{});
    h=CreateFileW(large.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);
    require(h!=INVALID_HANDLE_VALUE,"large fixture");
    // Sparse NTFS fixture avoids multi-GiB physical allocation.
    DWORD returned=0;BOOL sparse=DeviceIoControl(h,FSCTL_SET_SPARSE,nullptr,0,nullptr,0,&returned,nullptr);
    LARGE_INTEGER size{};size.QuadPart=0x100000000LL+17;
    BOOL sized=sparse&&SetFilePointerEx(h,size,nullptr,FILE_BEGIN)&&SetEndOfFile(h);CloseHandle(h);
    require(sized,"sparse >4GiB fixture");
    auto ls=snapshot_file(large);require(ls.size==static_cast<std::uint64_t>(size.QuadPart),"64-bit snapshot");
    reject(checksum_file(large,ls,{},[&](auto done,auto total){require(total==ls.size,"64-bit progress");return done==0;}),ChecksumStatus::cancelled);
    // Worker-thread integration contract: caller remains available while worker
    // hashes and can request stop. Wait for a progress checkpoint, not a sleep.
    std::atomic<bool> reached=false;
    FileChecksumResult workerResult;
    auto start=std::chrono::steady_clock::now();
    std::jthread worker([&](std::stop_token token){
        workerResult=checksum_file(large,ls,token,[&](auto done,auto){
            if(done){reached.store(true);while(!token.stop_requested())std::this_thread::yield();}
            return true;
        });
    });
    while(!reached.load()&&std::chrono::steady_clock::now()-start<std::chrono::seconds(5))std::this_thread::yield();
    auto cancel=std::chrono::steady_clock::now();worker.request_stop();worker.join();
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-cancel).count();
    require(reached.load()&&ms<2000,"worker cancellation latency");reject(workerResult,ChecksumStatus::cancelled);
    std::cout<<"Native file checksum snapshot, replacement, truncation, read-only, empty, cancellation, 64-bit size PASS; worker cancel ms="<<ms<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
