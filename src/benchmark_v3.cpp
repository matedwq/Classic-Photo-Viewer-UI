#include "benchmark_v3.hpp"
#include "benchmark_decode.hpp"
#include "benchmark_encode.hpp"
#include "deflate.hpp"
#include "dng.hpp"
#include "professional.hpp"

namespace cpv::bench::v3 {
namespace {
using encode::le;
Bytes sensor(const Case& c,std::stop_token stop){
    // Little-endian RGGB DNG with a single lossless Deflate strip.
    Bytes samples;
    samples.reserve(2*c.w*c.h);
    for(unsigned y=0;y<c.h;++y){
        encode::poll(stop);
        for(unsigned x=0;x<c.w;++x){
            auto p=sample(Scene::landscape,x,y,c.w,c.h);
            auto v=((x^y)&1)?p.g:(y&1)?p.b:p.r;
            le(samples,64+v*248+(noise(x,y)&63),2);
        }
    }
    auto z=deflate::encode_zlib(samples,3,deflate::BlockMode::dynamic);
    Bytes out{'I','I',42,0,8,0,0,0};
    constexpr unsigned count=15;
    le(out,count,2);
    auto entry=[&](unsigned tag,unsigned value,unsigned type=4,unsigned n=1){
        le(out,tag,2);le(out,type,2);le(out,n);le(out,value);
    };
    entry(256,c.w);entry(257,c.h);entry(258,16,3);entry(259,8,3);entry(262,32803,3);
    entry(273,14+12*count);entry(274,1,3);entry(277,1,3);entry(278,c.h);
    entry(279,unsigned(z.size()));entry(33421,0x20002,3,2);entry(33422,0x02010100,1,4);
    entry(50706,0x0401,1,4);entry(50714,64);entry(50717,65535);
    le(out,0);encode::append(out,z);return out;
}
Bytes radiance(const Case& c,std::stop_token stop){
    auto s="#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y "+std::to_string(c.h)+" +X "+std::to_string(c.w)+"\n";
    Bytes out(s.begin(),s.end());
    for(unsigned y=0;y<c.h;++y){
        encode::poll(stop);
        encode::be(out,0x02020000|c.w);
        for(unsigned channel=0;channel<4;++channel){
            for(unsigned x=0;x<c.w;x+=32){
                out.push_back(160);
                auto level=channel==3?124+(x/256+y/128)%9:128+((x/16+y/8+37*channel)&127);
                out.push_back(std::uint8_t(level));
            }
        }
    }
    return out;
}
Bytes drawing(const Case& c,std::stop_token stop){
    std::string xml="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""+std::to_string(c.w)+
        "\" height=\""+std::to_string(c.h)+"\"><rect width=\"100%\" height=\"100%\" fill=\"#142642\"/>";
    constexpr const char* inks[]={"#64aad1","#388897","#f3b040","#ca4f61"};
    for(unsigned i=0;i<1200;++i){
        encode::poll(stop);
        xml+="<rect x=\""+std::to_string(48*(i%40)+1)+".25\" y=\""+std::to_string(36*(i/40)+1)+
            "\" width=\"45.5\" height=\""+std::to_string(8+noise(i,5)%26)+"\" fill=\""+inks[noise(i,1)%4]+"\"/>";
    }
    xml+="</svg>";
    View rawText{reinterpret_cast<const std::uint8_t*>(xml.data()),xml.size()};
    auto z=deflate::encode_zlib(rawText,16,deflate::BlockMode::dynamic);
    Bytes out{31,139,8,0,0,0,0,0,0,255};
    encode::append(out,View(z).subspan(2,z.size()-6));
    unsigned crc=~0u;
    for(auto b:rawText){
        crc^=b;
        for(int k=0;k<8;++k)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);
    }
    le(out,~crc);le(out,unsigned(xml.size()));return out;
}
}
Bytes prepare(unsigned index,std::stop_token stop){
    auto c=tests.at(index).image;
    encode::poll(stop);
    auto jpeg=[&](Scene scene,bool progressive){
        return encode::jpeg({int(c.w),int(c.h),scene,stop},progressive);
    };
    switch(index){
    case 0:return jpeg(Scene::city,true);
    case 1:return encode::webp({int(c.w),int(c.h),Scene::portrait,stop},false,1);
    case 2:return encode::make(4,stop);
    case 3:return encode::make(7,stop);
    case 4:return encode::make(13,stop);
    case 5:return radiance(c,stop);
    case 6:return sensor(c,stop);
    case 7:return drawing(c,stop);
    case 8:return jpeg(Scene::night,false);
    case 9:{
        Bytes folder;
        for(auto scene:{Scene::landscape,Scene::city,Scene::portrait}){
            auto b=jpeg(scene,false);le(folder,unsigned(b.size()));encode::append(folder,b);
        }
        return folder;
    }
    default:throw std::invalid_argument("Unknown CPV-3 input");
    }
}
double units(const Work& w){
    auto& c=w.image;
    if(w.group==thumbnails){
        auto size=thumbnail_size(c.w,c.h,256);
        return double(size.width)*size.height/1e6;
    }
    if(latency(w))return 1.;
    return double(c.w)*c.h*c.frames/(w.group==raw||w.group==vector?1e6:1e9);
}
detail::Trial execute(View data,unsigned i,std::stop_token stop){
    auto& w=tests.at(i);
    auto& c=w.image;
    if(w.group<=animations)
        return detail::decode(data,c,w.group==photos?photo:w.group==thumbnails?thumb:animation,stop);
    detail::Trial t;
    detail::check(stop);
    t.began=detail::now();
    if(latency(w)){
        // Keep the displayed surface alive until the next one is ready.
        // Timings include dispatch and full decode, never output validation.
        std::array<View,3> items{data};
        if(w.group==navigation){
            for(auto& b:items){
                if(data.size()<4)throw std::runtime_error("Missing navigation input");
                std::uint32_t n;
                std::memcpy(&n,data.data(),4);
                data=data.subspan(4);
                if(n>data.size())throw std::runtime_error("Short navigation input");
                b=data.first(n);data=data.subspan(n);
            }
        }
        Image displayed;
        constexpr unsigned order[]={0,1,2,1,0,2};
        const unsigned steps=w.group==first?1:6;
        for(unsigned k=0;k<steps;++k){
            detail::check(stop);
            bool preview=false;
            const auto begin=detail::now();
            auto next=decode_for_viewer(items[order[k]],preview);
            displayed=std::move(next);
            t.ms+=detail::now()-begin;
            if(preview)throw std::runtime_error("Preview in navigation test");
            t.observe(c,displayed);
        }
        t.ms/=steps;
    }else{
        Image im;
        if(w.group==hdr)im=decode_hdr(data,{});
        else if(w.group==raw)im=decode_dng(data);
        else im=decode_image(data);
        t.ms=detail::now()-t.began;
        t.observe(c,im);
    }
    return t;
}
}
