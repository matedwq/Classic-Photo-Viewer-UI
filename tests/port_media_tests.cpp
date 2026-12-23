#include "../ports/macos-arm64/media.hpp"
#include "benchmark_encode.hpp"
#include "benchmark_reference.hpp"
#include "benchmark_decode.hpp"
#include <iostream>
namespace fs=std::filesystem;
int main()try{
    using namespace cpv::bench;
    const auto folder=fs::temp_directory_path()/("cpv-port-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(folder))return 1;
    struct Guard{fs::path p;~Guard(){std::error_code ec;fs::remove_all(p,ec);}} guard{folder};
    unsigned checks=0;
    for(unsigned i=0;i<cases.size();++i){
        const auto& c=cases[i];
        std::cout<<c.name<<std::endl;
        auto bytes=encode::make(i);
        if(c.thumbnail){
            auto file=folder/"test.JPG";
            std::ofstream f(file,std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());f.close();
            if(!f)return 2;
            for(auto edge:{96u,256u,512u,1024u}){
                double start=detail::now();
                auto pixels=cpv::mac::thumbnail(file,edge);
                std::cout<<edge<<" px "<<detail::now()-start<<" ms\n";
                auto size=cpv::thumbnail_size(c.w,c.h,edge);
                if(pixels.width!=size.width||pixels.height!=size.height)return 3;
                if(edge==256){
                    detail::Digest digest;
                    digest.observe(pixels.pixels);
                    if(digest.value()!=detail::reference[i][1].digest)return 4;
                    ++checks;
                }
            }
        }
        cpv::mac::Media m;
        m.decode(std::move(bytes));
        if(m.partial||m.preview)return 5;
        detail::Trial t;
        for(unsigned frame=0;frame<c.frames;++frame){
            if(frame&&(!m.animation||!m.animation->advance()||m.animation->index()!=frame))return 6;
            t.observe(c,m.frame());
        }
        if(t.pixels.value()!=detail::reference[i][0].digest)return 7;
        ++checks;
    }
    const auto first=folder/"a.png",last=folder/"z.AVIF";
    for(auto& p:{first,last,folder/"a.txt"})std::ofstream(p).put('x');
    if(cpv::mac::adjacent(first,-1)!=last||cpv::mac::adjacent(last,1)!=first)return 8;
    std::cout<<"Verified "<<checks<<" pinned display, playback and thumbnail outputs\n";
    return checks==28?0:9;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 10;}
