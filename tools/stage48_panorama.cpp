// Independent periodic 4:2:0 progressive test stream. The small reference
// is decoded densely. The large image uses packed AC bands and lazy crops.
#include "photo_detail.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
struct Writer{
    Bytes& b;
    unsigned acc=0,n=0;
    void bit(unsigned v){
        acc=(acc<<1)|(v&1);
        if(++n==8){
            b.push_back(std::uint8_t(acc));
            if(acc==255)b.push_back(0);
            n=acc=0;
        }
    }
    void end(){while(n)bit(1);}
};
Bytes encode(unsigned w,unsigned h){
    Bytes b{255,216,255,219,0,67,0};
    b.insert(b.end(),64,25);
    b.insert(b.end(),{255,196,0,39,0,1});b.insert(b.end(),16,0);
    b.insert(b.end(),{16,1,1});b.insert(b.end(),14,0);b.insert(b.end(),{0,1});
    b.insert(b.end(),{255,194,0,17,8});
    for(auto v:{h,w}){
        b.push_back(std::uint8_t(v>>8));b.push_back(std::uint8_t(v));
    }
    b.insert(b.end(),{3,1,34,0,2,17,0,3,17,0,255,218,0,12,3,1,0,2,0,3,0,0,0,0});
    Writer out{b};
    for(unsigned k=0;k<(w+15)/16*((h+15)/16)*6;++k)out.bit(0);
    out.end();
    for(unsigned pass=0;pass<2;++pass)for(unsigned id=1;id<=3;++id){
        b.insert(b.end(),{255,218,0,8,1,std::uint8_t(id),0,1,63,std::uint8_t(pass?16:1)});
        const unsigned step=id==1?8:16;
        for(unsigned y=0;y<h;y+=step)for(unsigned x=0;x<w;x+=step){
            const unsigned phase=(x/step)%5+2*((y/step)%2)+id;
            const bool nonzero=(phase%3)!=0;
            if(!pass&&nonzero){
                out.bit(1);out.bit(0);out.bit(phase);
            }
            out.bit(0);
            if(pass&&nonzero)out.bit(phase/2);
        }
        out.end();
    }
    b.insert(b.end(),{255,217});return b;
}
void check(unsigned w,unsigned h){
    const auto small=decode_jpeg(encode(w%80+240,h%32+128));
    auto encoded=encode(w,h);
    std::shared_ptr<const PhotoDetail> detail;
    auto view=open_jpeg_view(encoded,detail);
    if(!detail||view.partial||detail->width!=w||detail->height!=h)
        throw std::runtime_error("no refinable image");
    auto pos=[](unsigned p,unsigned size,unsigned base,unsigned period){
        return p<period?p:p+period>size?base-(size-p):period+p%period;
    };
    for(unsigned y:{0u,1u,39u,h/2,h-23})for(unsigned x:{0u,1u,95u,w/2,w-31}){
        auto crop=detail->region(x,y,31,23);
        for(unsigned j=0;j<23;++j)for(unsigned i=0;i<31;++i){
            auto src=small.pixels.data()+4*(pos(y+j,h,small.height,32)*small.width+pos(x+i,w,small.width,80));
            auto dst=crop.pixels.data()+4*(j*31+i);
            if(!std::equal(src,src+4,dst))throw std::runtime_error("chroma or AC mismatch");
        }
    }
    std::cout<<w<<" x "<<h<<" overview 1/"<<view.reduction<<" exact 25/25 crops\n";
}
}
int main()try{
    check(12003,4103);
    check(26003,8003);
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
