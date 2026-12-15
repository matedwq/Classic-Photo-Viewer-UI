// Test-only timing of the complete native AVIF graph decode. Hashing and file
// I/O are outside decoder timings. No external decoder, GUI or format dispatch.
#include "avif_raster.hpp"
#include "checksums.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif
namespace {
std::string sha256(std::span<const std::uint8_t> data){
    cpv::ChecksumStream hash;hash.update(data);return hash.digest().sha256;
}
std::pair<std::uint64_t,const char*> peak_memory(){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};counters.cb=sizeof(counters);
    if(!GetProcessMemoryInfo(GetCurrentProcess(),&counters,sizeof(counters)))
        throw std::runtime_error("AVIF benchmark process memory unavailable");
    return {counters.PeakWorkingSetSize/1024,"windows_peak_working_set"};
#elif defined(__linux__)
    // ru_maxrss can include a forked Python parent's high-water mark. VmHWM
    // reports this executable's address space, including all native decoding.
    std::ifstream status("/proc/self/status");
    std::string key,unit,line;std::uint64_t kib=0;
    while(status>>key){
        if(key=="VmHWM:"){
            if(!(status>>kib>>unit)||unit!="kB")throw std::runtime_error("AVIF benchmark VmHWM format");
            break;
        }
        std::getline(status,line);
    }
    return {kib,"linux_vm_hwm"};
#else
    throw std::runtime_error("AVIF benchmark process memory unsupported on this platform");
#endif
}
} // namespace
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: avif_benchmark INPUT");
    using Clock=std::chrono::steady_clock;
    const auto ms=[](auto start,auto end){return std::chrono::duration<double,std::milli>(end-start).count();};
    const auto read_start=Clock::now();
    std::ifstream input(argv[1],std::ios::binary|std::ios::ate);
    if(!input)throw std::runtime_error("AVIF benchmark input open");
    const auto size=input.tellg();
    if(size<=0||size>std::streamoff(256u*1024u*1024u))throw std::runtime_error("AVIF benchmark input budget");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("AVIF benchmark input read");
    input.close();const double read_ms=ms(read_start,Clock::now());
    const auto source_sha=sha256(bytes);
    std::array<double,3> timings{};
    std::string output_sha;unsigned width=0,height=0;std::size_t output_bytes=0;
    for(unsigned iteration=0;iteration<timings.size();++iteration){
        const auto start=Clock::now();
        const auto image=cpv::decode_avif_image_primary(bytes);
        timings[iteration]=ms(start,Clock::now());
        if(!std::isfinite(timings[iteration])||timings[iteration]<=0||timings[iteration]>600000)
            throw std::runtime_error("AVIF benchmark decode duration guard");
        if(!image.width||!image.height||image.pixels.size()!=std::size_t(image.width)*image.height*4)
            throw std::runtime_error("AVIF benchmark output geometry");
        const auto digest=sha256(image.pixels);
        if(iteration&&(image.width!=width||image.height!=height||image.pixels.size()!=output_bytes||digest!=output_sha))
            throw std::runtime_error("AVIF benchmark nondeterministic output");
        width=image.width;height=image.height;output_bytes=image.pixels.size();output_sha=digest;
    }
    if(sha256(bytes)!=source_sha)throw std::runtime_error("AVIF benchmark mutated input");
    const auto [rss,metric]=peak_memory();
    if(!rss||rss>2ull*1024*1024)throw std::runtime_error("AVIF benchmark peak memory guard");
    const double median=(timings[1]+timings[2])/2;
    std::cout<<std::setprecision(12)
        <<"{\"schema_version\":1,\"decoder\":\"native_avif_scalar\","
        <<"\"simd_comparison\":\"not_applicable_no_avif_simd\","
        <<"\"cold_definition\":\"first_decode_in_fresh_process_input_already_read\","
        <<"\"width\":"<<width<<",\"height\":"<<height<<",\"bytes\":"<<output_bytes
        <<",\"input_sha256\":\""<<source_sha<<"\",\"bgra_sha256\":\""<<output_sha
        <<"\",\"read_ms\":"<<read_ms<<",\"first_decode_ms\":"<<timings[0]
        <<",\"warm_median_ms\":"<<median<<",\"warm_min_ms\":"<<std::min(timings[1],timings[2])
        <<",\"warm_max_ms\":"<<std::max(timings[1],timings[2])
        <<",\"megapixels_per_second\":"<<(double(width)*height/1000/median)
        <<",\"peak_rss_kib\":"<<rss<<",\"memory_metric\":\""<<metric
        <<"\",\"decode_ms\":["<<timings[0]<<','<<timings[1]<<','<<timings[2]<<"]}\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
