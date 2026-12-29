// Offline comparison of general VP8L decoding and the row collector.
// Build with the same flags as tools/stage55_motion.cpp. No file inputs.
#include "animation_rows.hpp"
#include "benchmark_encode.hpp"
#include "webp_lossless.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using namespace cpv;
using cpv::bench::encode::Bits;
void check(bool ok){if(!ok)throw std::runtime_error("row comparison failed");}

struct Writer {
    Bits bits;
    std::vector<std::uint8_t> ref;
    Writer(unsigned w,unsigned h){
        bits.put(47,8);bits.put(w-1,14);bits.put(h-1,14);bits.put(1);bits.put(0,6);
        // A complete canonical alphabet with nine-bit lengths and a
        // single left-neighbour distance. Keep transparent RGB samples.
        for(unsigned plane=0;plane<4;++plane){
            bits.put(0);bits.put(10,4);
            for(unsigned k=0;k<14;++k)bits.put(k==11||k==12,3);
            bits.put(0);
            for(unsigned k=0;k<(plane?256u:280u);++k)bits.put(!plane&&k>=232);
        }
        bits.put(9,4);
        ref.reserve(std::size_t(w)*h*4);
    }
    void code(unsigned symbol,bool green=false){
        const bool large=green&&symbol>=232;
        const unsigned n=symbol+(large?232:0);
        for(int k=large?8:7;k>=0;--k)bits.put((n>>k)&1);
    }
    void literal(unsigned v){
        const unsigned b=v&255,g=(v+231)&255,r=(v*3)&255,a=(v*7)&255;
        code(g,true);code(r);code(b);code(a);
        for(auto x:{b,g,r,a})ref.push_back(std::uint8_t(x));
    }
    void copy(unsigned count){
        check(count&&count<=4096&&!ref.empty());
        if(count<=4)code(255+count,true);
        else{
            const auto k=std::bit_width(count-1)-2;
            code(256+2*k+((count-1)>>k),true);bits.put(count-1,k);
        }
        for(unsigned i=0;i<4*count;++i)ref.push_back(ref[ref.size()-4]);
    }
    void verify(unsigned width,unsigned height){
        check(ref.size()==std::size_t(width)*height*4);
        for(int mode=0;mode<3;++mode){
            ScopedDecodePolicy policy({true,mode==0});
            AnimationRows rows;
            auto im=decode_webp_lossless(bits.b,mode==2?&rows:nullptr);
            if(rows.matches(im))rows.expand(im);
            check(im.width==width&&im.height==height&&im.pixels==ref);
        }
    }
};
}
int main()try{
    unsigned cases=0;
    for(unsigned w:{127,128,257,513,1023,2048,4097}){
        const auto h=std::max(47u,1+131072/w);
        for(unsigned test=0;test<8;++test){
            Writer writer(w,h);
            for(unsigned pos=0;pos<w*h;){
                const unsigned x=pos%w,y=pos/w;
                if(!pos||!x||test==7){writer.literal(test==7?pos:y/(1u<<test));++pos;continue;}
                unsigned run=test==0?w-x:test==1?4096:test==2?1+(pos*97)%4096:
                    test==3?1+(y%5):test==4?std::min(258u,w-x):w-x;
                run=std::min(run,w*h-pos);
                writer.copy(run);pos+=run;
            }
            writer.verify(w,h);
            ++cases;
        }
    }
    std::cout<<cases<<" VP8L rasters, scalar, automatic and compact PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
