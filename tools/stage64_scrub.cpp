// Fresh process. Time both the first visit and interleaved Quick Look
// requests. Avoid the OS thumbnail cache. Verify each result separately.
#include "media.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_data.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
int main()try{
    using namespace cpv::bench;
    using Clock=std::chrono::steady_clock;
    constexpr unsigned casesToTest[]{0,3,4,6};
    std::vector<cpv::ThumbnailBitmap> results;
    for(auto i:casesToTest){
        auto bytes=encode::make(i);
        if(bytes.size()!=sizes[i])return 2;
        std::ofstream out("visit-"+std::to_string(i),std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        out.close();
        if(!out)return 3;
    }
    for(unsigned visit=0;visit<9;++visit){
        unsigned k=0;
        for(auto i:casesToTest){
            auto path="visit-"+std::to_string(i);
            auto start=Clock::now();
            auto result=cpv::mac::thumbnail(path,256);
            auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            if(!visit)results.push_back(result);
            if(result.pixels.empty()||results[k].pixels!=result.pixels||
               results[k].width!=result.width||results[k].height!=result.height)return 4;
            std::uint64_t sum=0;
            for(auto v:result.pixels)sum=sum*131+v;
            std::cout<<visit<<' '<<i<<' '<<ns<<' '<<sum<<'\n';
            ++k;
        }
    }
    // An edge change must miss even when the file bytes are identical.
    if(std::max(cpv::mac::thumbnail("visit-0",96).width,cpv::mac::thumbnail("visit-0",96).height)!=96)return 5;
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
