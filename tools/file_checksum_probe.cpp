// Test-only production file checksum adapter; sparse creation only in
// the explicit fixture mode, never linked into the viewer.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>
#include <psapi.h>
#include "file_checksums.hpp"
#include <chrono>
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <atomic>
#include <iomanip>
using namespace cpv;
void require(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
int wmain(int argc,wchar_t** argv){try{
    if(argc!=2&&argc!=3)throw std::runtime_error("usage: file_checksum_probe path [--make-sparse]");
    std::filesystem::path p(argv[1]);
    if(argc==3){
        require(std::wstring_view(argv[2])==L"--make-sparse","fixture option");
        HANDLE h=CreateFileW(p.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
        require(h!=INVALID_HANDLE_VALUE,"create fixture");
        DWORD returned=0;LARGE_INTEGER n{};n.QuadPart=0x100000000LL+17;
        BOOL ok=DeviceIoControl(h,FSCTL_SET_SPARSE,nullptr,0,nullptr,0,&returned,nullptr)
            &&SetFilePointerEx(h,n,nullptr,FILE_BEGIN)&&SetEndOfFile(h);
        CloseHandle(h);require(ok,"sparse fixture size");return 0;
    }
    auto snap=snapshot_file(p);
    std::atomic<bool> finished=false;
    std::atomic<std::uint64_t> current=0;
    std::uint64_t calls=0,last=0,max_chunk=0,polls=0;
    FileChecksumResult result;
    auto start=std::chrono::steady_clock::now();
    std::jthread worker([&](std::stop_token stop){
        result=checksum_file(p,snap,stop,[&](auto done,auto total){
            require(total==snap.size&&done>=last&&done<=total,"progress contract");
            max_chunk=std::max(max_chunk,done-last);
            last=done;++calls;current.store(done);return true;
        });
        finished.store(true);
    });
    while(!finished.load()){
        (void)current.load();++polls;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    worker.join();
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    require(result.status==ChecksumStatus::success&&result.values&&last==snap.size&&calls>0
        &&max_chunk<=checksum_read_chunk&&snapshot_file(p)==snap,"checksum snapshot/progress");
    PROCESS_MEMORY_COUNTERS_EX m{};m.cb=sizeof(m);
    require(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m),sizeof(m))!=0,"memory");
    require(m.PeakWorkingSetSize<=64ull*1024*1024,"bounded working set");
    const auto& q=*result.values;
    std::cout<<q.bytes<<' '<<q.crc32<<' '<<q.md5<<' '<<q.sha1<<' '<<q.sha256<<' '<<q.sha512<<' '
        <<std::fixed<<std::setprecision(3)<<ms<<' '<<m.PeakWorkingSetSize/1024<<' '<<calls<<' '<<max_chunk<<' '<<polls<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
