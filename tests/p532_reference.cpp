// Standalone offline calibration. Never auto-tune a score to the user's PC.
#include "benchmark_data.hpp"
#include "benchmark_decode.hpp"
#include "benchmark_scene.hpp"
#include "checksums.hpp"
#include <fstream>
#include <iostream>
using namespace cpv::bench;
int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    std::ifstream file(argv[1],std::ios::binary);
    Bytes raw(std::istreambuf_iterator<char>(file),{});
    cpv::ChecksumStream sums;
    sums.update(raw);
    if(sums.digest().sha256!=pack_sha)return 3;
    View rest=raw;
    for(unsigned i=0;i<cases.size();++i){
        auto& c=cases[i];
        Bytes generated;
        View input;
        if(i<sizes.size()){
            input=rest.first(sizes[i]);
            rest=rest.subspan(sizes[i]);
        }else{
            generated=bitmap(c.w,c.h);
            input=generated;
        }
        for(auto op:{c.frames>1?animation:photo,thumb}){
            if(op==thumb&&!c.thumbnail)continue;
            auto hash=detail::decode(input,c,op,{}).pixels.value();
            std::array<double,7> times{};
            for(auto& t:times){
                auto result=detail::decode(input,c,op,{});
                if(hash!=result.pixels.value())return 4;
                t=result.ms;
            }
            std::sort(times.begin(),times.end());
            std::cout<<"CPV_REFERENCE "<<i<<" "<<op<<" "<<times[3]<<" "<<hash<<std::endl;
        }
    }
    return rest.empty()?0:5;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
