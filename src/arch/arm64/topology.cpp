#include "build_architecture.hpp"
#include <algorithm>
#include <cstdint>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <memory>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace cpv {
#ifdef _WIN32
bool arm_has_dotprod() noexcept {
#if defined(_WIN32) && defined(_MSC_VER) && !defined(__clang__)
    // Windows 10 2004 and later. Older SDKs omit the name (feature 43).
    return IsProcessorFeaturePresent(43)!=FALSE;
#elif defined(__ARM_FEATURE_DOTPROD)
    return true;
#else
    return false;
#endif
}
#endif
// Count physical cores by efficiency class once, outside inner loops. Give
// interactive decodes priority on the faster cluster without pinning threads
// or relying on a particular SoC name. Reserve capacity on low-memory PCs.
static unsigned detect_capacity() noexcept {
    unsigned cores=std::max(1u,std::thread::hardware_concurrency()),fast=0;
    std::uint64_t ram=0;
#if defined(_WIN32)
    MEMORYSTATUSEX memory{sizeof(memory)};
    if(GlobalMemoryStatusEx(&memory))ram=memory.ullTotalPhys;
    DWORD bytes=0;
    GetLogicalProcessorInformationEx(RelationProcessorCore,nullptr,&bytes);
    if(bytes&&bytes<1024*1024){
        std::unique_ptr<unsigned char[]> buf(new(std::nothrow) unsigned char[bytes]);
        if(buf&&GetLogicalProcessorInformationEx(RelationProcessorCore,
            reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.get()),&bytes)){
            unsigned total=0,best=0;
            for(DWORD pos=0;pos<bytes;){
                auto p=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buf.get()+pos);
                if(bytes-pos<sizeof(*p)||p->Size<sizeof(*p)||p->Size>bytes-pos)break;
                const auto rank=p->Processor.EfficiencyClass;
                if(rank>best){best=rank;fast=0;}
                if(rank==best)++fast;
                ++total;
                pos+=p->Size;
            }
            if(total)cores=std::min(cores,total);
        }
    }
#elif defined(__APPLE__)
    auto read=[](const char* key,auto& value){
        size_t bytes=sizeof(value);
        return sysctlbyname(key,&value,&bytes,nullptr,0)==0;
    };
    read("hw.physicalcpu",cores);
    read("hw.perflevel0.physicalcpu",fast);
    read("hw.memsize",ram);
#endif
    unsigned capacity=cores;
    if(fast&&fast<cores)capacity=fast+(cores-fast+1)/2;
    return std::clamp(capacity,1u,ram&&ram<=(4ull<<30)?3u:6u);
}
unsigned arm_decode_capacity() noexcept {
    static const unsigned capacity=detect_capacity();
    return capacity;
}
}
