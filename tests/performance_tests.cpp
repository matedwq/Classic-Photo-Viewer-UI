#include "thumbnail_decode.hpp"
#include "thumbnail_rows.hpp"
#include "pixel_ops.hpp"
#include "heif_parallel.hpp"
#include "viewport.hpp"
#include "deflate.hpp"
#include <iostream>

using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void require(bool ok){if(!ok)throw std::runtime_error("Performance parity");}
void capabilities_test(){
    using namespace pixel_ops;
    constexpr auto all=capabilities(~0u,~0u,~0u,~0u);
    static_assert(all.sse2&&all.ssse3&&all.sse41&&all.avx2&&all.avx512&&all.bmi2&&all.fma3);
    static_assert(!capabilities(0,~0u,~0u,~0u).sse2);
    static_assert(!capabilities(~0u,0,~0u,~0u).ssse3);
    static_assert(!capabilities(~0u,~(1u<<19),~0u,~0u).sse41);
    static_assert(!capabilities(~0u,~(1u<<12),~0u,~0u).fma3);
    static_assert(!capabilities(~0u,~0u,~256u,~0u).bmi2);
    for(auto mask:{1u<<26,1u<<27,1u<<28}){
        auto f=capabilities(~0u,~mask,~0u,~0u);
        require(!f.avx2&&!f.avx512&&!f.fma3&&f.bmi2);
    }
    for(unsigned state=0;state<256;++state){
        auto f=capabilities(~0u,~0u,~0u,state);
        require(f.avx2==((state&6)==6)&&f.fma3==f.avx2&&f.avx512==((state&230)==230));
    }
    for(auto mask:{32u,65536u,1u<<30})require(!capabilities(~0u,~0u,~mask,~0u).avx512);
    for(unsigned n=0;n<133;++n){
        Bytes in(n*3+1),out(n*4+4,19),expected=out;
        for(unsigned i=0;i<in.size();++i)in[i]=std::uint8_t(i*157);
        expand_mono(in.data()+1,out.data()+1,n);
        for(unsigned x=0;x<n;++x)for(unsigned k=0;k<4;++k)
            expected[1+4*x+k]=(k==3||(in[1+x/8]&(128u>>(x%8))))?255:0;
        require(out==expected);
        for(bool rgb:{false,true}){
            expand24(in.data()+1,out.data()+1,n,rgb);
            for(unsigned x=0;x<n;++x)for(unsigned k=0;k<4;++k)
                expected[1+4*x+k]=k==3?255:in[1+3*x+(rgb?2-k:k)];
            require(out==expected);
        }
        for(unsigned step:{1,2,3,4,6,8}){
            sub_filter(in.data()+1,out.data()+1,n,step);
            for(unsigned i=1;i<=n;++i)expected[i]=std::uint8_t(in[i]+(i>step?expected[i-step]:0));
            require(out==expected);
        }
    }
}
struct Source final: ThumbnailInputStream {
    Bytes data;
    std::size_t position{},total{};
    bool length(std::uint64_t& size)override{size=data.size();return true;}
    bool seek(std::uint64_t offset)override{if(offset>data.size())return false;position=offset;return true;}
    void rewind()override{position=0;}
    ThumbnailReadResult read(std::span<std::uint8_t> b)override{
        auto n=std::min({b.size(),data.size()-position,std::size_t(1009)});
        std::copy_n(data.data()+position,n,b.data());
        position+=n;total+=n;
        return {n,position==data.size()};
    }
};
void strips(){
    for(unsigned bits:{24,32})for(bool top:{false,true}){
        Source src;
        constexpr unsigned w=611,h=401,offset=9000;
        const auto stride=(w*bits+31)/32*4;
        src.data.resize(offset+stride*(h-1)+w*(bits/8));
        auto le=[&](unsigned i,unsigned v){for(unsigned k=0;k<4;++k)src.data[i+k]=v>>(8*k);};
        src.data[0]='B';src.data[1]='M';le(2,unsigned(src.data.size()));le(10,offset);le(14,40);
        le(18,w);le(22,top?0u-h:h);le(26,1+bits*65536);
        for(unsigned i=offset;i<src.data.size();++i)src.data[i]=std::uint8_t(i*151+i/23);
        const auto im=decode_bmp(src.data);
        for(unsigned edge:{1,96,128,256,512,1024}){
            src.total=0;
            auto result=decode_thumbnail_stream(src,edge);
            require(src.total==54+src.data.size()-offset);
            auto flipped=im;
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)
                std::copy_n(im.pixels.data()+4*(y*w+x),4,flipped.pixels.data()+4*(y*w+w-x-1));
            require(result.bitmap.pixels==make_thumbnail(flipped,edge,2).pixels);
        }
        unsigned calls=0;
        ThumbnailCancellation stop{[](void* p)noexcept{return ++*static_cast<unsigned*>(p)>=310;},&calls};
        src.total=0;
        try{(void)decode_thumbnail_stream(src,256,{},stop);require(false);}
        catch(const ThumbnailError& e){require(e.reason()==ThumbnailFailure::cancelled&&src.total<500000);}
    }
}
void alpha(){
    for(unsigned w:{1,13,257,65536}){
        unsigned h=w==65536?3:313;
        Image im{w,h,Bytes(w*h*4)},mirror=im;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)for(unsigned c=0;c<4;++c)
            im.pixels[4*(y*w+x)+c]=mirror.pixels[4*(y*w+w-x-1)+c]=std::uint8_t(x*31+y*17+c*19);
        for(unsigned edge:{1u,2u,96u,255u,512u}){
            ThumbnailRows rows(w,h,edge,{},{});
            for(unsigned y=0;y<h;++y)rows.append<4,true>(std::span(im.pixels).subspan(4*w*y,4*w));
            auto output=rows.finish();
            auto expected=make_thumbnail(mirror,edge,2);
            require(output.pixels==expected.pixels&&output.has_alpha==expected.has_alpha);
        }
    }
}
void regions(){
    Image im{127,113,Bytes(127*113*4)};
    for(unsigned i=0;i<im.pixels.size();++i)im.pixels[i]=std::uint8_t(i*157+i/37);
    for(bool opaque:{false,true}){
        if(opaque)for(unsigned i=3;i<im.pixels.size();i+=4)im.pixels[i]=255;
        SvgViewport r{641,719,103,227,345,295};
        auto result=viewport::raster_region(im,r,{});
        for(unsigned y=0;y<r.height;++y)for(unsigned x=0;x<r.width;++x){
            double fx=(r.x+x+.5)*im.width/r.pageWidth-.5,fy=(r.y+y+.5)*im.height/r.pageHeight-.5;
            auto u=unsigned(fx),v=unsigned(fy);
            auto dx=unsigned((fx-u)*256+.5),dy=unsigned((fy-v)*256+.5);
            std::uint64_t sum[4]{};
            for(unsigned j=0;j<2;++j)for(unsigned i=0;i<2;++i){
                auto p=im.pixels.data()+4*((v+j)*im.width+u+i);
                auto weight=std::uint64_t(p[3])*(i?dx:256-dx)*(j?dy:256-dy);
                sum[3]+=weight;
                for(unsigned c=0;c<3;++c)sum[c]+=weight*p[c];
            }
            auto q=result.pixels.data()+4*(y*r.width+x);
            for(unsigned c=0;c<3;++c)require(q[c]==(sum[3]?(sum[c]+sum[3]/2)/sum[3]:0));
            require(q[3]==(sum[3]+32768)/65536);
        }
    }
    std::stop_source stop;
    stop.request_stop();
    try{(void)viewport::raster_region(im,{127,113,0,0,65,64},stop.get_token());}
    catch(const std::runtime_error&){return;}
    require(false);
}
int main(){
    capabilities_test();
    strips();
    alpha();
    regions();
    DecodeLanes busy(6);
    require(busy.count()<=6&&DecodeLanes(6).count()==1);
    std::cout<<"CPU masks, scanlines, clipped tiles, alpha, strip reads, cancellation and nested worker caps PASS\n";
}
