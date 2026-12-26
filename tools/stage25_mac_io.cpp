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
    if(argc!=2&&argc!=3)return 2;
    for(unsigned i=0;i<cases.size();++i) {
        if(argc==3&&i!=std::stoul(argv[2]))continue;
        if(!cases[i].thumbnail&&cases[i].frames>1)continue;
        auto path="input-"+std::to_string(i);
        if(std::string_view(argv[1])=="prepare") {
            auto data=encode::make(i);
            std::ofstream file(path,std::ios::binary);
            file.write(reinterpret_cast<const char*>(data.data()),data.size());
            file.close();
            if(!file || data.size()!=sizes[i])return 3;
            continue;
        }
        if(cases[i].frames==1){
            std::vector<double> samples;
            std::uint32_t digest=0;
            for(int j=0;j<6;++j){
                auto start=Clock::now();
                cpv::mac::Media frame{std::filesystem::path(path)};
                auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                auto& im=frame.frame();
                if(im.width!=cases[i].w||im.height!=cases[i].h)return 7;
                auto value=cpv::image_crc32(im.pixels);
                if(j&&digest!=value)return 8;
                if(j)samples.push_back(elapsed);
                else std::cout<<"first-ms "<<argv[1]<<" "<<i<<" "<<elapsed<<" "<<value<<std::endl;
                digest=value;
            }
            std::ranges::sort(samples);
            std::cout<<"photo-ms "<<argv[1]<<" "<<i<<" "<<samples[2]<<" "<<samples.back()<<" "<<digest<<std::endl;
        }
        if(!cases[i].thumbnail)continue;
        for(unsigned edge:{256u,96u,128u,512u,1024u}) {
            auto firstStart=Clock::now();
            auto expected=cpv::mac::thumbnail(path,edge);
            auto first=std::chrono::duration<double,std::milli>(Clock::now()-firstStart).count();
            std::vector<double> samples(edge==256?9:5);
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
                std::cout<<"thumbdisk "<<argv[1]<<" "<<i<<" "<<samples[4]<<" "<<cases[i].name<<std::endl;
            std::cout<<"edge-ms "<<argv[1]<<" "<<i<<" "<<edge<<" "<<first<<" "<<samples[samples.size()/2]<<" "<<samples[(samples.size()*95-1)/100]<<std::endl;
        }
    }
    if(std::string_view(argv[1])!="prepare") {
        rusage usage{};
        if(getrusage(RUSAGE_SELF,&usage))return 6;
        std::cout<<"peak-rss "<<argv[1]<<" "<<usage.ru_maxrss<<std::endl;
    }
}
