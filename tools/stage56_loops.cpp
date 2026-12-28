// Pair this standalone probe with the codec and benchmark inputs from
// each checkout. Define CPV_PRE_151 only for the 1.5.0 headers.
#include "benchmark_encode.hpp"
#include "decode_policy.hpp"
#include "png.hpp"
#include "viewer_playback.hpp"
#include <array>
#include <ctime>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cpv;
using namespace cpv::bench::encode;
using cpv::bench::Bytes;
using cpv::bench::View;
void set32(Bytes& b,std::size_t offset,unsigned n){
    for(unsigned i=0;i<4;++i)b.at(offset+i)=std::uint8_t(n>>(24-8*i));
}
Bytes apng(){
    // Add three of the original rectangles without exceeding the old
    // raw budget. Recompute all affected lengths, sequence fields and CRCs.
    const auto src=make(15);
    Bytes out(src.begin(),src.begin()+8);
    unsigned n=0,seq=0;
    auto emit=[&](std::string_view type,Bytes data){
        be(out,unsigned(data.size()));
        const auto start=out.size();
        out.insert(out.end(),type.begin(),type.end());
        append(out,data);
        be(out,image_crc32(View(out).subspan(start)));
    };
    for(unsigned pass=0;pass<2;++pass){
        for(std::size_t i=8;i<src.size();){
            unsigned count=0;
            for(unsigned j=0;j<4;++j)count=count*256+src.at(i+j);
            std::string_view type(reinterpret_cast<const char*>(src.data()+i+4),4);
            Bytes data(src.begin()+i+8,src.begin()+i+8+count);
            i+=count+12;
            if(type=="IEND"||(pass&&(type=="IHDR"||type=="acTL")))continue;
            if(type=="acTL")set32(data,0,15);
            if(type=="fcTL"&&n++==15)break;
            if(pass&&type=="IDAT"){type="fdAT";data.insert(data.begin(),4,0);}
            if(type=="fcTL"||type=="fdAT")set32(data,0,seq++);
            emit(type,std::move(data));
        }
    }
    emit("IEND",{});
    return out;
}
Bytes vectors(bool gzip){
    std::string s=R"({"w":256,"h":256,"fr":25,"ip":0,"op":16,"layers":[)";
    for(int i=0;i<16;++i){
        if(i)s+=',';
        s+=R"({"ty":1,"sc":"#237ea1","sh":256,"sw":)"+std::to_string(64+i*10)+
           R"(,"ip":)"+std::to_string(i)+R"(,"op":)"+std::to_string(i+1)+"}";
    }
    s+="]}";
    Bytes doc(s.begin(),s.end());
    if(!gzip)return doc;
    Bytes result{31,139,8,0,0,0,0,0,0,255,1};
    le(result,unsigned(doc.size()),2);le(result,~unsigned(doc.size()),2);
    append(result,doc);le(result,image_crc32(doc));le(result,unsigned(doc.size()));
    return result;
}
Bytes input(unsigned id){
    if(id==1)return webp({1920,1080,cpv::bench::Scene::motion,{}},false,15);
    if(id==2)return apng();
    if(id>=3)return vectors(id==4);
    auto gif=make(13);
    gif.pop_back();
    const Bytes loop(gif.begin()+800,gif.end());
    for(unsigned i=1;i<16;++i)append(gif,loop);
    gif.push_back(59);
    return gif;
}
ViewerPlayback open(unsigned id,Bytes data){
    bool partial=false;
    if(id==0){
#ifdef CPV_PRE_151
        auto movie=decode_gif_for_display(data,partial);
#else
        auto movie=prepare_gif_viewer(data,partial);
#endif
        if(partial)throw std::runtime_error("partial GIF");
        return ViewerPlayback(std::move(movie));
    }
    if(id==1)return ViewerPlayback(prepare_webp_viewer(std::move(data)));
    if(id==2){
        auto movie=prepare_apng_viewer(data,partial);
        if(partial)throw std::runtime_error("partial APNG");
        return ViewerPlayback(std::move(movie));
    }
    return ViewerPlayback(ScenePlayback(std::move(data)));
}
}
int main()try{
    // Measure CPU effort on one thread. Idle time and checksum verification
    // do not count towards the viewer work. Exercise the production SIMD.
    cpv::ScopedDecodePolicy policy({true,false});
    constexpr unsigned lengths[]={192,15,15,16,16};
    for(unsigned i=0;i<5;++i){
        auto data=input(i);
        const auto start=std::clock();
        auto player=open(i,std::move(data));
        auto setup=std::clock()-start;
        std::uint64_t fingerprint=0;
        std::array<std::clock_t,2> active{};
        for(unsigned sample=0;sample<=2*lengths[i];++sample){
            if(sample){
                auto before=std::clock();
                if(!player.advance())throw std::runtime_error("early stop");
                active[(sample-1)/lengths[i]]+=std::clock()-before;
            }
            if(player.index()!=sample%lengths[i]||player.completed_plays()!=sample/lengths[i])
                throw std::runtime_error("index");
            fingerprint=(fingerprint*131+cpv::image_crc32(player.image().pixels))*131+player.presentation_ns();
        }
        constexpr double ms=1000./CLOCKS_PER_SEC;
        std::cout<<i<<' '<<fingerprint<<' '<<setup*ms<<' '<<active[0]*ms<<' '<<active[1]*ms<<'\n';
    }
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
