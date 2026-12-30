#include "benchmark.hpp"
#include "benchmark_v3.hpp"
#include "benchmark_data.hpp"
#include "benchmark_decode.hpp"
#include "benchmark_reference.hpp"
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "pixel_ops.hpp"
#include "version.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <bit>
#include <thread>
#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif
#if defined(CPV_ARM64)
#if defined(_WIN32)
#include <winreg.h>
#endif
#elif defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#ifdef __linux__
#include <sys/sysinfo.h>
#include <sys/resource.h>
#endif

namespace cpv::bench {
namespace {
using namespace detail;
std::string brand(){
#ifdef CPV_ARM64
    char name[192]{};
#if defined(_WIN32)
    DWORD size=sizeof(name);
    if(RegGetValueA(HKEY_LOCAL_MACHINE,"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                    "ProcessorNameString",RRF_RT_REG_SZ,nullptr,name,&size)!=ERROR_SUCCESS)name[0]=0;
#elif defined(__APPLE__)
    size_t size=sizeof(name);
    if(sysctlbyname("machdep.cpu.brand_string",name,&size,nullptr,0))name[0]=0;
#endif
    for(auto& ch:name)if(ch&&(ch<32||ch>126||ch=='"'||ch=='\\'))ch=' ';
    return name[0]?name:"ARM64";
#else
    std::array<unsigned,13> words{};
    auto query=[](unsigned leaf,unsigned* out){
#if defined(_MSC_VER)
        int regs[4]{};
        __cpuid(regs,int(leaf));
        std::memcpy(out,regs,sizeof(regs));
#else
        __cpuid(leaf,out[0],out[1],out[2],out[3]);
#endif
    };
    query(0x80000000,words.data());
    if(words[0]<0x80000004)return "AMD64";
    for(unsigned i=0;i<3;i++)query(0x80000002+i,words.data()+4*i);
    std::string s(reinterpret_cast<const char*>(words.data()));
    for(char& ch:s)if(ch<32||ch>126||ch=='"'||ch=='\\')ch=' ';
    if(s.find_first_not_of(' ')==s.npos)return "AMD64";
    return s.substr(s.find_first_not_of(' '),s.find_last_not_of(' ')-s.find_first_not_of(' ')+1);
#endif
}
std::uint64_t available_mib(){
#ifdef _WIN32
    MEMORYSTATUSEX m{sizeof(m)};
    if(GlobalMemoryStatusEx(&m))return m.ullAvailPhys>>20;
#elif defined(__APPLE__)
    vm_statistics64_data_t stats{};
    mach_msg_type_number_t count=HOST_VM_INFO64_COUNT;
    auto host=mach_host_self();
    const auto status=host_statistics64(host,HOST_VM_INFO64,reinterpret_cast<host_info64_t>(&stats),&count);
    mach_port_deallocate(mach_task_self(),host);
    if(status==KERN_SUCCESS)
        return ((std::uint64_t(stats.free_count)+stats.inactive_count)*vm_page_size)>>20;
#elif defined(__linux__)
    struct sysinfo s{};
    if(!sysinfo(&s))return (std::uint64_t(s.freeram)*s.mem_unit)>>20;
#endif
    return 1024;
}
double median(std::vector<double>& v){
    std::sort(v.begin(),v.end());
    return (v[v.size()/2]+v[(v.size()-1)/2])*.5;
}
double units(const Result& r){
    auto c=cases[r.index];
    if(r.task==photo)return double(c.w)*c.h/1e6;
    return r.task==animation?double(c.frames):1.;
}
std::vector<Result> schedule(const Config& cfg){
    if(unsigned(cfg.suite)>=suites.size()||unsigned(cfg.mode)>=modes.size()||unsigned(cfg.execution)>=threads.size()||
       (cfg.jobs&&(cfg.execution!=Threads::multi||cfg.jobs<2||cfg.jobs>64||!std::has_single_bit(cfg.jobs)))||
       !supported(cfg.isa)||!cfg.minutes||cfg.minutes>1440||
       (cfg.tasks&~all_tasks)||(cfg.selected&~all_formats))throw std::invalid_argument("Invalid benchmark settings.");
    if(cfg.mode!=Mode::custom&&(cfg.selected!=all_formats||cfg.tasks!=all_tasks))
        throw std::invalid_argument("Use Custom to select individual tests.");
    std::vector<Result> rows;
    if(cfg.suite==Suite::cpv3){
        if(cfg.tasks!=all_tasks||!cfg.selected)throw std::invalid_argument("Select a CPV-3 workload.");
        for(unsigned i=0;i<v3::tests.size();++i)
            if(cfg.selected&(1u<<i))rows.push_back({i,workload});
        return rows;
    }
    for(auto task:{photo,thumb,animation})for(unsigned i=0;i<cases.size();++i){
        auto& c=cases[i];
        if(!(cfg.selected&(1u<<c.format))||!(cfg.tasks&task))continue;
        if(task==thumb?!c.thumbnail:(task==animation)!=(c.frames>1))continue;
        rows.push_back({i,task});
    }
    if(rows.empty())throw std::invalid_argument("Select at least one applicable format and test.");
    return rows;
}
// Each worker decodes an independent image, sharing only immutable compressed
// bytes. Do not create nested decoder pools in multi-image throughput mode.
unsigned workers(const Config& cfg,const Case& item){
    if(cfg.execution!=Threads::multi)return 1;
    auto budget=available_mib()/2;
    auto per_job=std::max<std::uint64_t>(256,(std::uint64_t(item.w)*item.h*32>>20)+128);
    return std::max(1u,std::min({cfg.jobs?cfg.jobs:64u,std::thread::hardware_concurrency(),unsigned(budget/per_job)}));
}
void measure(View data,Result& r,Config cfg,std::stop_token stop,const std::function<void()>& step){
    const auto* work=r.task==workload?&v3::tests.at(r.index):nullptr;
    const auto& c=work?work->image:cases[r.index];
    const auto expected=work?work->pixels:reference[r.index][r.task==thumb].digest;
    const auto policy=DecodePolicy{cfg.execution!=Threads::automatic,cfg.isa==Simd::scalar,cfg.isa==Simd::avx2};
    auto one=[&](){
        ScopedDecodePolicy scope(policy);
        auto t=work?v3::execute(data,r.index,stop):decode(data,c,r.task,stop);
        if(t.pixels.value()!=expected||t.ms<=0)throw std::runtime_error("Pixel check or clock failed.");
        return t;
    };
    one(); // warm-up, including dispatch and lazy initialization
    const unsigned count=r.workers=workers(cfg,c);
    const unsigned repeats=cfg.mode==Mode::extended?21:cfg.mode==Mode::stress?1:5;
    std::vector<double> times,rates;
    for(unsigned sample=0;sample<repeats;++sample){
        check(stop);
        std::array<Trial,64> trials{};
        if(count==1)trials[0]=one();
        else{
            std::array<std::exception_ptr,64> failures{};
            std::atomic<bool> go=false;
            std::atomic<unsigned> ready{};
            {
                std::vector<std::jthread> pool;
                try{
                    for(unsigned j=0;j<count;++j)pool.emplace_back([&,j](){
                        ++ready;
                        ready.notify_one();
                        go.wait(false);
                        try{trials[j]=one();}catch(...){failures[j]=std::current_exception();}
                    });
                }catch(...){go.store(true);go.notify_all();throw;}
                for(auto n=ready.load();n<count;n=ready.load())ready.wait(n);
                go.store(true);
                go.notify_all();
            }
            for(auto& e:failures)if(e)std::rethrow_exception(e);
        }
        double begin=trials[0].began,end=begin;
        for(unsigned j=0;j<count;++j){
            const auto& t=trials[j];
            begin=std::min(begin,t.began);
            end=std::max(end,t.began+t.ms);
            times.push_back(t.ms);
            r.working_set=std::max(r.working_set,t.resident);
        }
        rates.push_back(1000*(work?v3::units(*work):units(r))*count/(end-begin));
        step();
    }
    r.samples=unsigned(times.size());
    r.median_ms=median(times);
    r.p95_ms=times[(times.size()*95+99)/100-1];
    r.rate=work&&v3::latency(*work)?r.median_ms:median(rates);
}
}
static std::string instructions(){
    const auto f=pixel_ops::features();
    std::string list;
    auto add=[&](bool available,const char* name){
        if(available){if(!list.empty())list+=' ';list+=name;}
    };
    add(f.neon,"NEON");add(f.dotprod,"DotProd");
    add(f.sse2,"SSE2");add(f.ssse3,"SSSE3");add(f.sse41,"SSE4.1");
    add(f.avx2,"AVX2");add(f.fma3,"FMA3");add(f.bmi2,"BMI2");add(f.avx512,"AVX-512");add(f.vnni,"VNNI");
    return list.empty()?"Scalar":list;
}
std::string selected_instructions(Simd isa){
    ScopedDecodePolicy scope({false,isa==Simd::scalar,isa==Simd::avx2});
    return instructions();
}
Machine system_info(){
    Machine out;
    out.cpu=brand();
    out.logical=std::max(1u,std::thread::hardware_concurrency());
#ifdef _WIN32
    MEMORYSTATUSEX m{sizeof(m)};
    if(GlobalMemoryStatusEx(&m))out.ram_mib=m.ullTotalPhys>>20;
    DWORD n=0;
    GetLogicalProcessorInformationEx(RelationProcessorCore,nullptr,&n);
    Bytes info(n);
    auto p=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(info.data());
    if(n&&GetLogicalProcessorInformationEx(RelationProcessorCore,p,&n)){
        for(DWORD pos=0;pos<n;){
            auto core=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(info.data()+pos);
            if(!core->Size||core->Size>n-pos)break;
            ++out.cores;
            pos+=core->Size;
        }
    }
    out.logical=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
#elif defined(__APPLE__)
    size_t size=sizeof(out.cores);
    sysctlbyname("hw.physicalcpu",&out.cores,&size,nullptr,0);
    std::uint64_t bytes=0;
    size=sizeof(bytes);
    if(!sysctlbyname("hw.memsize",&bytes,&size,nullptr,0))out.ram_mib=bytes>>20;
#elif defined(__linux__)
    struct sysinfo m{};
    if(!sysinfo(&m))out.ram_mib=(std::uint64_t(m.totalram)*m.mem_unit)>>20;
#endif
    out.features=instructions();
    return out;
}
bool supported(Simd isa){
    const auto f=pixel_ops::features();
    return isa==Simd::automatic||isa==Simd::scalar||(isa==Simd::neon&&f.neon)||(isa==Simd::avx2&&f.avx2)||(isa==Simd::avx512&&f.avx512);
}
double relative_speed(const Result& r){
    if(r.task==workload){
        const auto& w=v3::tests.at(r.index);
        return v3::latency(w)?w.ms/r.rate:r.rate*w.ms/(1000*v3::units(w));
    }
    return r.rate*detail::reference[r.index][r.task==thumb].ms/(1000*units(r));
}
Scores score(const std::vector<Result>& rows){
    if(!rows.empty()&&rows.front().task==workload){
        unsigned seen=0;
        double sums[8]{},weights[8]{},total=0;
        for(auto& row:rows){
            if(row.task!=workload||row.index>=v3::tests.size()||!std::isfinite(row.rate)||
               row.rate<=0||(seen&(1u<<row.index)))return {};
            seen|=1u<<row.index;
            auto& w=v3::tests[row.index];
            double term=w.weight*std::log(relative_speed(row));
            sums[w.group]+=term;weights[w.group]+=w.weight;total+=term;
        }
        auto category=[&](unsigned g){return weights[g]?10000*std::exp(sums[g]/weights[g]):0.;};
        return {category(0),category(1),category(2),seen==all_formats?10000*std::exp(total/100):0.};
    }
    if(std::ranges::any_of(rows,[](auto& row){return row.task==workload;}))return {};
    // Equal shares within each family. Normalize each test independently
    // so different pixel counts and FPS cannot dominate a category.
    constexpr double weights[]={20,15,10,15,10,5,5};
    double sums[9]{},mass[9]{};
    bool seen[cases.size()][2]{};
    for(const auto& r:rows){
        if(r.index>=cases.size()||!std::isfinite(r.rate)||r.rate<=0)return {};
        const auto& c=cases[r.index];
        if(r.task==thumb?!c.thumbnail:r.task!=(c.frames==1?photo:animation))return {};
        if(seen[r.index][r.task==thumb])return {};
        seen[r.index][r.task==thumb]=true;
        unsigned group=r.task==thumb?7:r.task==animation?8:c.format;
        auto base=1000*units(r)/reference[r.index][r.task==thumb].ms;
        sums[group]+=std::log(r.rate/base);
        ++mass[group];
    }
    double photo_sum=0,photo_mass=0;
    for(unsigned i=0;i<7;++i)if(mass[i]){
        photo_sum+=weights[i]*sums[i]/mass[i];photo_mass+=weights[i];
    }
    Scores s;
    if(photo_mass)s.photos=10000*std::exp(photo_sum/photo_mass);
    if(mass[7])s.thumbnails=10000*std::exp(sums[7]/mass[7]);
    if(mass[8])s.animations=10000*std::exp(sums[8]/mass[8]);
    if(rows.size()==schedule({}).size())
        s.overall=10000*std::exp((photo_sum+10*sums[7]/mass[7]+10*sums[8]/mass[8])/100);
    return s;
}
Report run(const Config& cfg,std::stop_token stop,const Notify& notify){
    auto jobs=schedule(cfg);
    check(stop);
    Report report{};
    for(wchar_t ch:version_text)if(ch)report.version+=char(ch);
    report.machine=system_info();
    report.config=cfg;
    Progress p;
    // Allocate only after Run. Thumbnail, photo and repeated stress jobs share
    // immutable input. The storage never survives a run or a cancellation.
    const double preparing=now();
    std::array<Bytes,cases.size()> inputs;
    std::array<bool,cases.size()> needed{};
    for(const auto& job:jobs)needed[job.index]=true;
    p.total=unsigned(std::ranges::count(needed,true));
    for(unsigned i=0;i<inputs.size();++i)if(needed[i]){
        const auto* work=cfg.suite==Suite::cpv3?&v3::tests.at(i):nullptr;
        p.activity=std::string("Preparing in RAM   /   ")+(work?work->image.name:cases[i].name);
        if(notify)notify(p);
        auto& input=inputs[i];
        input=work?v3::prepare(i,stop):encode::make(i,stop);
        check(stop);
        Digest stream;
        stream.observe(input);
        if(input.size()!=(work?work->bytes:sizes[i])||stream.value()!=(work?work->input:fingerprints[i]))
            throw std::runtime_error(std::string(work?work->image.name:cases[i].name)+" - input verification failed.");
        ++p.done;
        if(notify)notify(p);
        check(stop);
    }
    report.preparation_ms=now()-preparing;
    p.done=0;
    bool stress=cfg.mode==Mode::stress;
    auto started=now();
    const double duration=cfg.minutes*60000.;
    const unsigned repeats=cfg.mode==Mode::extended?21:stress?1:5;
    p.total=stress?1000:unsigned(jobs.size())*repeats;
    auto progress=[&](){
        if(stress)p.done=unsigned(std::min(1000.,(now()-started)*1000/duration));
        if(notify)notify(p);
    };
    do{
        ++p.pass;
        unsigned finished=0;
        for(auto r:jobs){
            check(stop);
            if(stress&&now()-started>=duration)break;
            p.activity=label(r);
            progress();
            try{
                measure(inputs[r.index],r,cfg,stop,[&](){if(!stress)++p.done;progress();});
            }catch(const std::exception& e){throw std::runtime_error(p.activity+" - "+e.what());}
            check(stop);
            auto old=std::ranges::find_if(p.rows,[&](auto a){return a.index==r.index&&a.task==r.task;});
            if(old==p.rows.end())p.rows.push_back(r);
            else *old=r;
            ++finished;
            progress();
        }
        if(finished==jobs.size())report.passes=p.pass;
    }while(stress&&now()-started<duration);
    check(stop);
    report.rows=std::move(p.rows);
    report.complete=report.rows.size()==jobs.size();
    if(report.complete&&!stress)report.scores=score(report.rows);
    report.peak_bytes=memory(true);
#ifdef __linux__
    struct rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)==0)report.peak_bytes=std::uint64_t(usage.ru_maxrss)*1024;
#endif
    return report;
}
}
