#pragma once
#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace cpv::bench {
using Bytes=std::vector<std::uint8_t>;
using View=std::span<const std::uint8_t>;
enum class Suite { cpv2, cpv3 };
inline constexpr std::array suites{"CPV-2","CPV-3"};
enum class Mode { standard,extended,stress,custom };
enum class Threads { automatic,single,multi };
enum class Simd { automatic,scalar,avx2,avx512,neon };
enum class Output { text,csv,json };
inline constexpr std::array formats{"JPEG","PNG","WebP","HEIC","AVIF","JPEG XL","BMP","GIF","Animated WebP","APNG"};
inline constexpr std::array modes{"Standard","Extended","Stress Test","Custom"};
inline constexpr std::array threads{"Auto (Viewer)","Single Thread","Multi Thread (Batch)"};
inline constexpr std::array simd{"Auto","Scalar","AVX2","AVX-512","NEON"};
inline constexpr unsigned all_formats=(1u<<formats.size())-1;
inline constexpr unsigned all_tasks=7;
enum Task:unsigned { photo=1,thumb=2,animation=4,workload=8 };
struct Case {
    unsigned format,w,h,frames;
    const char* name;
    // One thumbnail workload per format family.
    bool thumbnail;
};
inline constexpr std::array<Case,18> cases{{
    {0,4000,3000,1,"JPEG 12 MP baseline",true},
    {0,6000,4000,1,"JPEG 24 MP progressive",false},
    {0,8000,6000,1,"JPEG 48 MP baseline",false},
    {1,2000,2000,1,"PNG 4 MP RGB",false},
    {1,4000,3000,1,"PNG 12 MP RGBA",true},
    {2,2000,2000,1,"WebP 4 MP lossless",false},
    {2,4000,3000,1,"WebP 12 MP lossy",true},
    {3,4000,3000,1,"HEIC 12 MP 8-bit",true},
    {3,8000,6000,1,"HEIC 48 MP 10-bit",false},
    {4,2000,2000,1,"AVIF 4 MP 8-bit",true},
    {4,4000,3000,1,"AVIF 12 MP 10-bit",false},
    {5,4000,3000,1,"JPEG XL 12 MP lossy",true},
    {5,6000,4000,1,"JPEG XL 24 MP lossless",false},
    {7,800,600,12,"GIF 800 x 600",true},
    {8,1920,1080,12,"Animated WebP 1080p",true},
    {9,1920,1080,12,"APNG 1080p",true},
    {6,4000,3000,1,"BMP 12 MP",true},
    {6,8000,6000,1,"BMP 48 MP",false}
}};
struct Config {
    Mode mode=Mode::standard;
    Threads execution=Threads::automatic;
    Simd isa=Simd::automatic;
    unsigned selected=all_formats,tasks=all_tasks,minutes=10,jobs=0;
    Suite suite=Suite::cpv2;
};
struct Machine {
    std::string cpu,features;
    unsigned cores=0,logical=0;
    std::uint64_t ram_mib=0;
};
struct Result {
    unsigned index{};
    Task task{};
    unsigned workers{},samples{};
    std::uint64_t working_set{};
    double median_ms{},p95_ms{},rate{};
};
struct Scores {double photos{},thumbnails{},animations{},overall{};};
struct Report {
    std::string version;
    Config config;
    Machine machine;
    std::vector<Result> rows;
    Scores scores;
    std::uint64_t peak_bytes{};
    double preparation_ms{};
    unsigned passes{};
    bool complete{};
};
struct Progress {
    unsigned done{},total{},pass{};
    std::string activity;
    std::vector<Result> rows;
};
using Notify=std::function<void(const Progress&)>;
struct Cancelled {};
Machine system_info();
std::string selected_instructions(Simd);
bool supported(Simd isa);
Report run(const Config&,std::stop_token stop={},const Notify& notify={});
std::string performance(const Result&);
std::string label(const Result&);
std::string serialize(const Report&,Output);
Report read_comparison(std::string_view json,const Report& current);
Scores score(const std::vector<Result>& rows);
double relative_speed(const Result&);
}
