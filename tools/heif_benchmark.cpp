// Test-only isolated production decode timing. No GUI or external codecs.
#include "image_decode.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif
int main(int argc,char** argv){try{
    using Clock=std::chrono::steady_clock;
    auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    if(argc!=2)throw std::runtime_error("usage: heif_benchmark input");
    const auto start=Clock::now();
    std::ifstream in(argv[1],std::ios::binary|std::ios::ate);if(!in)throw std::runtime_error("open");
    const auto n=in.tellg();if(n<=0||n>std::streamoff(256u*1024u*1024u))throw std::runtime_error("size");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))throw std::runtime_error("read");
    in.close();const double read_ms=ms(start,Clock::now());
    std::vector<double> timings;std::uint64_t checksum=0;unsigned w=0,h=0;
    unsigned repeats=1;
    for(unsigned i=0;i<5;++i){
        double total=0;
        const unsigned batch=i?repeats:1;
        for(unsigned j=0;j<batch;++j){
        const auto a=Clock::now();auto im=cpv::decode_image(bytes);const auto b=Clock::now();
        const double elapsed=ms(a,b);
        if(elapsed<=0||elapsed>120000)throw std::runtime_error("decode duration guard");
        total+=elapsed;
        std::uint64_t v=14695981039346656037ull;
        for(auto c:im.pixels){v^=c;v*=1099511628211ull;}
        if(i&&(v!=checksum||w!=im.width||h!=im.height))throw std::runtime_error("non-deterministic decode");
        w=im.width;h=im.height;checksum=v;
        }
        timings.push_back(total/batch);
        if(!i&&std::uint64_t(w)*h<=65536)repeats=64;
    }
    std::uint64_t rss=0;
    const char* memory_metric="unsupported";
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS c{};c.cb=sizeof(c);
    if(!GetProcessMemoryInfo(GetCurrentProcess(),&c,sizeof(c)))throw std::runtime_error("working set");
    rss=c.PeakWorkingSetSize/1024;
    memory_metric="windows_peak_working_set";
#elif defined(__linux__)
    // VmHWM belongs to the current executable's address space. A fork/exec
    // child can otherwise inherit the parent's ru_maxrss accounting.
    std::ifstream status("/proc/self/status");
    std::string key,unit,line;
    while(status>>key){
        if(key=="VmHWM:"){
            if(!(status>>rss>>unit)||unit!="kB")throw std::runtime_error("VmHWM format");
            break;
        }
        std::getline(status,line);
    }
    if(!rss)throw std::runtime_error("VmHWM unavailable");
    memory_metric="linux_vm_hwm";
#endif
    if(!rss||rss>2ull*1024*1024)throw std::runtime_error("peak memory guard");
    auto sorted=timings;sorted.erase(sorted.begin());std::sort(sorted.begin(),sorted.end());
    const double median=(sorted[1]+sorted[2])/2;
#ifdef CPV_HEVC_BASELINE
    constexpr const char* variant="g2a_transform";
#elif defined(CPV_HEVC_PREVIOUS)
    constexpr const char* variant="g2b1_sao";
#else
    constexpr const char* variant="candidate";
#endif
    std::cout<<std::setprecision(12)<<"{\"width\":"<<w<<",\"height\":"<<h<<",\"read_ms\":"<<read_ms
             <<",\"warm_repeats\":"<<repeats<<",\"first_decode_ms\":"<<timings[0]<<",\"median_ms\":"<<median
             <<",\"min_ms\":"<<sorted.front()<<",\"max_ms\":"<<sorted.back()
             <<",\"variant\":\""<<variant<<"\",\"peak_rss_kib\":"<<rss<<",\"memory_metric\":\""<<memory_metric<<"\",\"megapixels_per_second\":"<<(double(w)*h/1000/median)
             <<",\"fnv64\":\""<<checksum<<"\",\"decode_ms\":[";
    for(unsigned i=0;i<timings.size();++i)std::cout<<(i?",":"")<<timings[i];
    std::cout<<"]}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
