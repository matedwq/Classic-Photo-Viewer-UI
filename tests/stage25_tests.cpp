#include "chroma_pair.hpp"
#include "deflate.hpp"
#include "thumbnail_core.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool value){if(!value)throw std::runtime_error("stage 25 comparison failed");}
void centered(){
    std::array<std::uint8_t,520> a,b,out;
    for(unsigned i=0;i<a.size();++i){a[i]=std::uint8_t(91*i+17);b[i]=std::uint8_t(3*i*i);}
    for(bool scalar:{true,false}){
        ScopedDecodePolicy policy({false,scalar,false});
        for(unsigned w=1;w<=1025;++w){
            unsigned n=(w+1)/2;
            for(unsigned x=0;x<w;x+=256){
                const unsigned m=std::min(256u,w-x);
                out.fill(37);chroma::expand(a.data(),b.data(),n,x,m,out.data()+1);
                check(out[0]==37&&out[m+1]==37);
                for(unsigned j=0;j<m;++j){
                    unsigned k=(x+j)/2,t=j%2?std::min(k+1,n-1):k?k-1:0;
                    check(out[j+1]==(9*a[k]+3*b[k]+3*a[t]+b[t]+8)/16);
                }
            }
        }
    }
}
void history(){
    for(unsigned stride:{1u,3u,71u,1023u,32001u,32768u,65539u}){
        const unsigned rows=1+200000/stride;
        Bytes src(rows*stride);
        for(unsigned i=0;i<src.size();++i)
            src[i]=i<32768?std::uint8_t((i*1717u)^(i>>5)):src[i-(i%1000<400?3:32768)];
        for(auto mode:{deflate::BlockMode::stored,deflate::BlockMode::dynamic}){
            auto z=deflate::encode_zlib(src,4,mode);
            unsigned y=0;
            deflate::inflate_zlib_rows(z,stride,rows,[&](auto row){
                check(y<rows&&row.size()==stride&&std::equal(row.begin(),row.end(),src.begin()+y*stride));++y;
            });
            check(y==rows);
            z.back()^=1;
            bool rejected=false;
            try{deflate::inflate_zlib_rows(z,stride,rows,[](auto){});}
            catch(const std::runtime_error&){rejected=true;}
            check(rejected);
        }
    }
}
void oriented(){
    Image im{811,667,Bytes(811*667*4)};
    for(bool alpha:{true,false}){
        for(unsigned i=0;i<im.pixels.size();++i)
            im.pixels[i]=!alpha&&i%4==3?255:std::uint8_t((i*41)^(i>>8));
        for(unsigned edge:{1u,96u,257u,512u}){
            const auto ref=make_thumbnail(im,edge,1);
            for(unsigned o=2;o<=8;++o){
                const auto test=make_thumbnail(im,edge,o);
                check(test.width==(o>=5?ref.height:ref.width)&&test.height==(o>=5?ref.width:ref.height));
                check(test.has_alpha==ref.has_alpha);
                for(unsigned y=0;y<ref.height;++y)for(unsigned x=0;x<ref.width;++x){
                    auto u=o==2||o==3||o==7||o==8?ref.width-1-x:x;
                    auto v=o==3||o==4||o==6||o==7?ref.height-1-y:y;
                    if(o>=5)std::swap(u,v);
                    check(std::equal(ref.pixels.data()+4*(y*ref.width+x),ref.pixels.data()+4*(y*ref.width+x+1),
                                     test.pixels.data()+4*(v*test.width+u)));
                }
            }
        }
    }
    unsigned calls=0;
    try{
        make_thumbnail(im,128,6,{}, {[](void* p) noexcept{return ++*static_cast<unsigned*>(p)>=4;},&calls});
    }catch(const ThumbnailError& e){check(e.reason()==ThumbnailFailure::cancelled&&calls==4);return;}
    check(false);
}
std::uint64_t peak(){
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS m{};
    check(GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof(m))!=0);
    return m.PeakWorkingSetSize;
#else
    rusage u{};check(getrusage(RUSAGE_SELF,&u)==0);
#ifdef __APPLE__
    return u.ru_maxrss;
#else
    return std::uint64_t(u.ru_maxrss)*1024;
#endif
#endif
}
void session(){
    using Clock=std::chrono::steady_clock;
    Bytes file(54+640*360*3);
    auto put=[&](unsigned p,unsigned v){for(unsigned k=0;k<4;++k)file[p+k]=std::uint8_t(v>>(k*8));};
    put(0,0x4d42);put(2,unsigned(file.size()));put(10,54);put(14,40);
    put(18,640);put(22,360);put(26,1+24*65536);
    for(unsigned i=54;i<file.size();++i)file[i]=std::uint8_t(i*7+i/257);
    auto start=Clock::now();
    std::array<Bytes,5> pixels;
    auto original=decode_bmp(file);
    for(unsigned i=0;i<1000;++i){
        auto im=decode_bmp(file);
        check(im.pixels==original.pixels);
        auto j=i%5;
        auto t=finish_thumbnail(std::move(im),std::array{96u,128u,256u,512u,1024u}[j],1,{},{});
        if(i<5)pixels[j]=std::move(t.pixels);
        else check(pixels[j]==t.pixels);
        if(i==99||i==499||i==999)
            std::cout<<"cycles "<<i+1<<" peak_bytes "<<peak()<<" elapsed_ms "
                     <<std::chrono::duration<double,std::milli>(Clock::now()-start).count()<<"\n";
    }
}
}
int main()try{
    session();centered();history();oriented();
    std::cout<<"Stage 25 PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
