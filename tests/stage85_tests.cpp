#include "raw_correction_fixture.hpp"
#include "jpeg.hpp"
#include "thumbnail_test_fixtures.hpp"

namespace {
void session(){
    const std::array<Bytes,4> inputs{thumbnail_fixture::jpeg(137,99), thumbnail_fixture::png(),
        thumbnail_fixture::bmp(75,85),
        Bytes{'G','I','F','8','9','a',1,0,1,0,128,0,0,0,0,0,255,255,255,
              44,0,0,0,0,1,0,1,0,0,2,2,68,1,0,59}};
    std::array<unsigned,5> edges{8,16,32,64,256};
    for(auto edge:edges){
        std::array<Image,4> full;
        std::array<ThumbnailBitmap,4> thumb;
        auto equal=[](const auto& a,const auto& b){
            check(!a.pixels.empty()&&a.width==b.width&&a.height==b.height&&a.pixels==b.pixels);
        };
        for(unsigned i=0;i<inputs.size();++i){
            full[i]=decode_image(inputs[i]);
            thumb[i]=decode_thumbnail(inputs[i],edge).bitmap;
        }
        for(unsigned i=0;i<1000;++i){
            if(i%50==0)reject([]{decode_thumbnail({},64);});
            auto n=i%inputs.size();
            equal(full[n],decode_image(inputs[n]));
            equal(thumb[n],decode_thumbnail(inputs[n],edge).bitmap);
        }
    }
}
void colour(){
    auto list=[](std::initializer_list<Bytes> ops){
        Bytes out;be(out,unsigned(ops.size()));
        for(auto& b:ops)out.insert(out.end(),b.begin()+4,b.end());
        return bayer(51022,out);
    };
    auto same=[](const Bytes& a,const Bytes& b){
        check(decode_dng(a).pixels==decode_dng(b).pixels);
        for(auto edge:{9,14,36,48,256})
            check(decode_thumbnail(a,edge).bitmap.pixels==decode_thumbnail(b,edge).bitmap.pixels);
    };
    Bytes area;
    for(auto v:{0,0,32,48,0,3,1,1})be(area,v);
    auto poly=[&](double a,double b){
        Bytes p=area;be(p,1);real64(p,a);real64(p,b);
        return operation(8,p);
    };
    auto axis=[&](unsigned op,float v){
        Bytes p=area;
        unsigned count=(op&1)?48:32;be(p,count);
        for(unsigned i=0;i<count;++i)be(p,std::bit_cast<unsigned>(v));
        return operation(op,p);
    };
    Bytes gm=area;be(gm,1);be(gm,1);
    for(double v:{1.,1.,0.,0.})real64(gm,v);
    be(gm,3);
    for(unsigned i=0;i<3;++i)be(gm,0x3f000000u);
    auto gain=operation(9,gm);
    Bytes w;be(w,1);
    for(double v:{1.,0.,0.,0.,0.,0.,.5,.5})real64(w,v);
    auto warp=operation(1,w);
    auto shift=axis(10,.125f);
    auto a=list({poly(.125,.5)}),b=list({poly(.0625,.5)});
    check(decode_dng(a).pixels!=decode_dng(b).pixels);
    for(auto factor:{axis(12,.5f),axis(13,.5f),gain}){
        same(list({factor,shift}),a);
        same(list({shift,factor}),b);
        same(list({factor,axis(11,.125f)}),a);
        same(list({factor,warp,shift}),list({warp,poly(.125,.5)}));
        same(list({shift,warp,factor}),list({warp,poly(.0625,.5)}));
    }
    // A short non-zero lookup table repeats the last entry.
    Bytes table=area;be(table,2);add(table,{0x10,0,0x80,0});
    auto value=operation(7,table);
    same(list({poly(.5,0),value}),list({poly(32768./65535.,0)}));
    same(list({poly(0,0),value}),list({poly(4096./65535.,0)}));
    auto gains=[](unsigned first,unsigned n,unsigned rows,unsigned cols,float g){
        Bytes map;
        for(auto k:{0u,0u,32u,48u,first,n,rows,cols,1u,1u})be(map,k);
        for(double p:{1.,1.,0.,0.})real64(map,p);
        be(map,1);be(map,std::bit_cast<unsigned>(g));
        return operation(9,map);
    };
    const auto half=gains(0,3,1,1,.5f);
    same(list({half}),list({gain}));
    same(list({half,shift,half}),list({poly(.0625,.25)}));
    same(list({half,warp,half}),list({warp,poly(0,.25)}));
    same(list({gains(0,1,1,1,.5f),gains(1,2,1,1,.5f)}),list({half}));
    Bytes pitch;
    for(unsigned k:{0u,0u,32u,48u,1u,1u,2u,3u,1u})be(pitch,k);
    real64(pitch,0);real64(pitch,.5);
    same(list({gains(1,1,2,3,.5f)}),list({operation(8,pitch)}));
    Bytes lens;
    for(double p:{.125,0.,0.,0.,0.,.5,.5})real64(lens,p);
    auto radial=operation(3,lens);
    same(list({shift,radial,half}),list({shift,radial,axis(13,.5f)}));
    same(list({shift,warp,radial}),list({warp,shift,radial}));
    check(decode_dng(list({shift,radial})).pixels!=decode_dng(list({radial,shift})).pixels);
    for(auto bad:{gains(2,2,1,1,1),gains(0,1,0,1,1),gains(0,1,1,1,0)})
        reject([&]{raw::unpack_dng(list({half,bad}));});
}

// Exercise dense blocks with no EOB, short symbols, zero runs, stuffed
// bytes, long magnitudes and unaligned restart boundaries in one scan.
Bytes baseline(bool restart){
    Bytes b{255,216},q(65,8);
    q[0]=0;marker(b,219,q);
    marker(b,192,Bytes{8,5,255,7,253,3,1,17,0,2,17,0,3,17,0});
    Bytes tables(35);
    tables[1]=1;tables[17]=1;tables[18]=16;tables[21]=5;
    add(tables,{1,33,240,0,10});
    marker(b,196,tables);
    if(restart)marker(b,221,Bytes{0,97});
    marker(b,218,Bytes{3,1,0,2,0,3,0,0,63,0});
    unsigned used=0,byte=0;
    auto bits=[&](unsigned value,unsigned n){
        while(n){
            byte=(byte<<1)|((value>>--n)&1);
            if(++used==8){
                b.push_back(std::uint8_t(byte));
                if(byte==255)b.push_back(0);
                used=byte=0;
            }
        }
    };
    auto pad=[&]{if(used)bits(255,8-used);};
    for(unsigned i=0;i<256*192;++i){
        if(i&&restart&&i%97==0){
            pad();add(b,{255,std::uint8_t(208+(i/97-1)%8)});
        }
        for(unsigned j=0;j<3;++j){
            bits(i&1,2);
            switch((i+j)%5){
            case 0:for(unsigned p=0;p<21;++p)bits(3,4);continue;
            case 1:bits(2,3);bits(2,3);bits(2,3);break;
            case 2:bits(4,3);bits(1023,10);break;
            case 3:for(unsigned p=0;p<8;++p)bits(p%2,4);break;
            }
            bits(3,3);
        }
    }
    pad();add(b,{255,217});
    return b;
}
void images(){
    for(bool restart:{false,true}){
        auto bytes=baseline(restart);
        auto image=decode_jpeg_reduced(bytes,8);
        // Exercise the long-magnitude prefix path and in-place luma plane.
        const auto full=decode_jpeg(bytes);
        {
            ScopedDecodePolicy scalar({true,true});
            check(full.pixels==decode_jpeg(bytes).pixels);
        }
        check(image.width==256&&image.height==192);
        auto t=decode_thumbnail(bytes,128).bitmap;
        {
            ScopedDecodePolicy scalar({true,true});
            check(image.pixels==decode_jpeg_reduced(bytes,8).pixels);
            check(t.pixels==decode_thumbnail(bytes,128).bitmap.pixels);
        }
        bytes.resize(bytes.size()-62);
        reject([&]{decode_jpeg_reduced(bytes,8);});
    }
}
}
int main()try{
    colour();images();session();
    std::cout<<"Stage 85 passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
