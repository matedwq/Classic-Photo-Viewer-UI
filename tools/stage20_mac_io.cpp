// Qualification only. Use the actual Quick Look file stream and admission path.
// Generate the ten inputs once. Exclude preparation, hashing and Finder caching.
#include "media.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_data.hpp"
#include <chrono>
#include <sys/resource.h>
#include <iostream>

int main(int argc,char** argv) {
    using namespace cpv::bench;
    using Clock=std::chrono::steady_clock;
    if(argc!=2)return 2;
    for(unsigned i=0;i<cases.size();++i) {
        if(!cases[i].thumbnail)continue;
        auto path="input-"+std::to_string(i);
        if(std::string_view(argv[1])=="prepare") {
            auto data=encode::make(i);
            std::ofstream file(path,std::ios::binary);
            file.write(reinterpret_cast<const char*>(data.data()),data.size());
            file.close();
            if(!file || data.size()!=sizes[i])return 3;
            continue;
        }
        for(unsigned edge:{256u,96u,128u,512u,1024u}) {
            auto firstStart=Clock::now();
            auto expected=cpv::mac::thumbnail(path,edge);
            auto first=std::chrono::duration<double,std::milli>(Clock::now()-firstStart).count();
            std::vector<double> samples(edge==256?21:5);
            for(auto& ms:samples) {
                auto start=Clock::now();
                auto bitmap=cpv::mac::thumbnail(path,edge);
                ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                if(bitmap.width!=expected.width || bitmap.height!=expected.height ||
                   bitmap.has_alpha!=expected.has_alpha || bitmap.pixels!=expected.pixels)return 4;
            }
            std::ranges::sort(samples);
            auto out="pixels-"+std::to_string(edge)+"-"+std::to_string(i)+"-"+argv[1];
            std::ofstream file(out,std::ios::binary);
            file<<expected.width<<" "<<expected.height<<" "<<expected.has_alpha<<"\n";
            file.write(reinterpret_cast<const char*>(expected.pixels.data()),expected.pixels.size());
            file.close();
            if(!file)return 5;
            if(edge==256)
                std::cout<<"thumbdisk "<<argv[1]<<" "<<i<<" "<<samples[10]<<" "<<cases[i].name<<std::endl;
            std::cout<<"edge-ms "<<argv[1]<<" "<<i<<" "<<edge<<" "<<first<<" "<<samples[samples.size()/2]<<" "<<samples[(samples.size()*95-1)/100]<<std::endl;
        }
    }
    if(std::string_view(argv[1])!="prepare") {
        rusage usage{};
        if(getrusage(RUSAGE_SELF,&usage))return 6;
        std::cout<<"peak-rss "<<argv[1]<<" "<<usage.ru_maxrss<<std::endl;
    }
}
