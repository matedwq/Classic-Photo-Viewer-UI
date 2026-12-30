#include "deflate.hpp"
#include "animation_rows.hpp"
#include "heif_parallel.hpp"
#include "pixel_ops.hpp"
#include "row_sums.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace {
using namespace cpv;
using pack::Bytes;
void expect(bool ok){if(!ok)throw std::runtime_error("Native arithmetic mismatch");}
void partial_bands(){
    constexpr unsigned w=451,h=372;
    Image a{w,h,Bytes(4*w*h)},b=a,decoded;
    for(unsigned y=0;y<h;++y){
        for(unsigned x=0;x<w;++x){
            const unsigned k=4*(y*w+x);
            a.pixels[k]=b.pixels[k]=std::uint8_t(x);
            a.pixels[k+1]=std::uint8_t(y/11);
            b.pixels[k+1]=std::uint8_t(y/13);
            // Changes below alpha zero and at the final byte must survive.
            if(x==159 || (x==w-1 && y>=350))b.pixels[k+2]=19;
            if(x==w-1 && y<20)a.pixels[k+3]=99;
        }
    }
    AnimationRows first,second;
    auto x=a,y=b;
    expect(first.pack(x)&&second.pack(y));
    first.expand(decoded);
    expect(decoded.pixels==a.pixels);
    second.expand(decoded,&first);
    expect(decoded.pixels==b.pixels);
    first.expand(decoded,&second);
    expect(decoded.pixels==a.pixels);
}
void dispatch(){
    bool caught=false;
    try{
        heif_parallel_for(0,129,6,[](std::size_t i){
            if(i==83)throw std::runtime_error("stop");
        });
    }catch(const std::runtime_error&){caught=true;}
    expect(caught);
    std::array<unsigned,257> slots{};
    heif_parallel_for(0,slots.size(),6,[&](std::size_t i){slots[i]=unsigned(i+1);});
    for(unsigned i=0;i<slots.size();++i)expect(slots[i]==i+1);
}
void checksums(){
    using namespace deflate;
    for(unsigned n:{15u,16u,127u,128u,255u,256u,511u,512u,1023u,4096u,4097u,8223u,65537u}){
        Bytes data(n);
        for(unsigned mode=0;mode<3;++mode){
            for(unsigned i=0;i<n;++i)data[i]=mode==0?255:mode==1?0:std::uint8_t((i*177773u)>>5);
            auto z=encode_zlib(data,1,BlockMode::stored);
            unsigned a=1,b=0,v=0;
            for(auto x:data){a=(a+x)%65521;b=(b+a)%65521;}
            for(auto x:pack::View(z).last(4))v=(v<<8)|x;
            expect(v==((b<<16)|a));
            expect(inflate_zlib(z,n)==data);
            auto member=pack::View(z).subspan(2,z.size()-6);
            Bytes raw(member.begin(),member.end());
            raw.push_back(0);
            std::size_t used=0;
            expect(inflate_medical(raw,n,used)==data&&used==member.size());
            bool strict=false;
            try{(void)inflate_raw_bounded(raw,n);}catch(const std::runtime_error&){strict=true;}
            expect(strict);
            bool limited=false;
            try{(void)inflate_medical(raw,n-1,used);}catch(const std::runtime_error&){limited=true;}
            expect(limited);
        }
    }
}
template<unsigned step>
void columns(){
    for(unsigned width:{5u,31u,32u,67u,257u})for(unsigned end:{1u,2u,5u,13u,255u,256u}){
        const unsigned stride=width*step+5,top=137,bottom=119,scale=256;
        Bytes bytes(stride*(end+1));
        for(unsigned i=0;i<bytes.size();++i)bytes[i]=i%11?std::uint8_t(i*183):255;
        std::vector<unsigned> out(width*4);
        pixel_ops::vertical_sums<step>(bytes.data(),stride,width,end,top,bottom,scale,out.data());
#ifdef CPV_ARM64
        constexpr unsigned resultStep=4;
#else
        constexpr unsigned resultStep=step;
#endif
        for(unsigned i=0;i<width;++i)for(unsigned k=0;k<3;++k){
            const auto* p=bytes.data()+step*i+k;
            unsigned expected=p[0]*top+p[end*stride]*bottom;
            for(unsigned j=1;j<end;++j)expected+=p[j*stride]*scale;
            expect(out[resultStep*i+k]==expected);
        }
    }
}
}
int main(){
    using namespace cpv;
    using namespace pixel_ops;
    constexpr unsigned d=1u<<26,c=0x1c081200,b=0x40010020,v=1u<<11;
    static_assert(capabilities(d,c,b,0xe6,v).vnni);
    static_assert(!capabilities(d,c,b,0x06,v).vnni);
    static_assert(!capabilities(d,c,b,0xe6,0).vnni);
    static_assert(!capabilities(d,c,b&~32u,0xe6,v).vnni);
    const auto f=features();
    std::printf("SSE4.1=%d AVX2=%d FMA=%d BMI2=%d AVX512=%d VNNI=%d NEON=%d DotProd=%d\n",
        f.sse41,f.avx2,f.fma3,f.bmi2,f.avx512,f.vnni,f.neon,f.dotprod);
    for(unsigned mode=0;mode<3;++mode){
        ScopedDecodePolicy policy({false,mode==2,mode==1});
        if(mode)expect(!features().vnni&&!features().avx512);
        if(mode==2)expect(!features().neon&&!features().avx2&&!features().dotprod);
        dispatch();partial_bands();checksums();
        columns<3>();columns<4>();
        std::array<std::uint8_t,256> mono{};
        for(unsigned i=0;i<256;++i)mono[i]=std::uint8_t(i);
        Bytes pixels(256*8*4);
        expand_mono(mono.data(),pixels.data(),2047);
        for(unsigned i=0;i<2047;++i){
            auto expected=(mono[i/8]&(128u>>(i%8)))?255:0;
            for(unsigned k=0;k<3;++k)expect(pixels[4*i+k]==expected);
            expect(pixels[4*i+3]==255);
        }
        expect(pixels.back()==0);
    }
}
