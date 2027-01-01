#include "artwork_test_zip.hpp"
#include "decode_policy.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "raw.hpp"
#include "scene.hpp"
#include "thumbnail_decode.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace cpv;
void check(bool ok,std::source_location loc=std::source_location::current()){
    if(!ok)throw std::runtime_error("Stage 84 check at line "+std::to_string(loc.line()));
}
template<class F> void reject(F f){
    try{f();}catch(const std::runtime_error&){return;}
    check(false);
}

void real64(Bytes& b,double v){
    auto n=std::bit_cast<std::uint64_t>(v);
    be(b,unsigned(n>>32));be(b,unsigned(n));
}
Bytes operation(unsigned id,const Bytes& body){
    Bytes ops;
    for(auto k:{1u,id,0x01030000u,0u,unsigned(body.size())})be(ops,k);
    add(ops,body);return ops;
}
Bytes bayer(unsigned tag,const Bytes& ops,bool baked=false){
    constexpr unsigned w=48,h=32,fields=13,offset=14+fields*12;
    Bytes b;
    auto field=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,v);
    };
    word(b,0x2a4949);word(b,8);word(b,fields,2);
    field(256,w);field(257,h);field(258,16,3);field(259,1,3);field(262,32803,3);
    field(273,offset+unsigned(ops.size()));field(277,1,3);field(278,h);field(279,w*h*2);
    field(33421,0x20002,3,2);field(33422,0x02010100,1,4);field(50706,0x401,1,4);
    field(tag,ops.empty()?0u:offset,7,ops.empty()?4u:unsigned(ops.size()));word(b,0);
    check(b.size()==offset);add(b,ops);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        const bool selected=x>=3&&x<41&&y>=4&&y<28&&x%2==1&&y%3==1;
        word(b,selected?(baked?32768:2):1000+37*x+167*y,2);
    }
    return b;
}
void camera(){
    // Black out one developed channel. Compare the same operation encoded
    // as a constant polynomial, a lookup table and two different strides.
    for(unsigned c=0;c<3;++c){
        Bytes area;
        for(auto k:{0u,0u,32u,48u,c,1u,1u,1u})be(area,k);
        auto table=area,poly=area;
        be(table,1);add(table,{0,0});
        be(poly,0);real64(poly,0.);
        auto reference=bayer(51022,operation(8,poly));
        auto full=decode_dng(reference).pixels;
        check(full!=decode_dng(bayer(51022,{})).pixels);
        auto poster=decode_thumbnail(reference,14).bitmap.pixels;
        for(unsigned op:{7,10,11,12,13}){
            auto body=area;
            if(op==7)body=table;
            else{
                unsigned count=op%2?48:32;
                be(body,count);
                for(unsigned i=0;i<count;++i)be(body,op<12?0xbf800000u:0u);
            }
            auto input=bayer(51022,operation(op,body));
            check(decode_dng(input).pixels==full);
            check(decode_thumbnail(input,14).bitmap.pixels==poster);
        }
        auto bad=poly;bad[19]=3;
        reject([&]{raw::unpack_dng(bayer(51022,operation(8,bad)));});
    }
    // A channel map before an identity warp must use the same coordinates.
    Bytes body;
    for(auto k:{1,3,31,46,0,2,2,3,0})be(body,k);
    real64(body,1);
    auto one=operation(8,body);
    Bytes warp;be(warp,1);
    for(double k:{1.,0.,0.,0.,0.,0.,.5,.5})real64(warp,k);
    auto identity=operation(1,warp);
    auto two=[](Bytes a,const Bytes& b){
        a[3]=2;a.insert(a.end(),b.begin()+4,b.end());return a;
    };
    auto a=decode_dng(bayer(51022,two(one,identity)));
    auto b=decode_dng(bayer(51022,two(identity,one)));
    check(a.pixels==b.pixels);
}
void photos(){
    Bytes b{255,216},q(65,8);q[0]=0;marker(b,219,q);
    marker(b,192,Bytes{8,5,255,7,253,3,1,17,0,2,17,0,3,17,0});
    Bytes tables(36);tables[1]=tables[19]=1;tables[18]=16;
    marker(b,196,tables);marker(b,221,Bytes{0,97});
    marker(b,218,Bytes{3,1,0,2,0,3,0,0,63,0});
    unsigned i=0;
    for(unsigned left=256*192;left;){
        unsigned num=std::min(left,97u),n=6*num;
        b.insert(b.end(),n/8,0);
        if(n%8)b.push_back(std::uint8_t((1u<<(8-n%8))-1));
        left-=num;
        if(left)add(b,{255,std::uint8_t(208+i++%8)});
    }
    add(b,{255,217});
    auto image=decode_image(b);
    check(image.width==2045&&image.height==1535);
    for(size_t p=0;p<image.pixels.size();p+=4)
        check(image.pixels[p]==128&&image.pixels[p+1]==128&&image.pixels[p+2]==128&&image.pixels[p+3]==255);
    {
        ScopedDecodePolicy scalar({true,true});
        check(image.pixels==decode_image(b).pixels);
    }
    for(unsigned step:{3,4,6,8}){
        auto make=[&](bool filters){
            Bytes data,above(step*521),row(above.size());
            unsigned random=19;
            for(unsigned y=0;y<73;++y){
                auto code=filters?y%5:0;
                data.push_back(std::uint8_t(code));
                for(size_t k=0;k<row.size();++k){
                    random=random*1664525u+1013904223u;
                    row[k]=std::uint8_t(random>>24);
                    int a=k>=step?row[k-step]:0,b=above[k],c=k>=step?above[k-step]:0;
                    int pa=std::abs(b-c),pb=std::abs(a-c),pc=std::abs(a+b-2*c);
                    int p=pa<=pb&&pa<=pc?a:pb<=pc?b:c;
                    int v=code==0?0:code==1?a:code==2?b:code==3?(a+b)/2:p;
                    data.push_back(std::uint8_t(row[k]-v));
                }
                row.swap(above);
            }
            Bytes png{137,80,78,71,13,10,26,10},header;
            be(header,521);be(header,73);
            add(header,{std::uint8_t(step>4?16:8),std::uint8_t(step%3?6:2),0,0,0});
            chunk(png,"IHDR",header);chunk(png,"IDAT",deflate::encode_zlib(data));chunk(png,"IEND",{});
            return png;
        };
        auto filtered=make(true),flat=make(false);
        check(decode_image(filtered).pixels==decode_image(flat).pixels);
        check(decode_thumbnail(filtered,96).bitmap.pixels==decode_thumbnail(flat,96).bitmap.pixels);
    }
}
void medical(){
    Bytes j{255,216};
    marker(j,247,Bytes{8,0,0,0,1,1,1,17,0});
    marker(j,218,Bytes{1,1,0,0,0,0});j.push_back(128);
    auto missing=j;
    add(missing,{255,217});
    reject([&]{decode_image(missing);});
    marker(j,220,Bytes{0,1});add(j,{255,217});
    check(decode_image(j).pixels==Bytes({0,0,0,255}));
    check(decode_thumbnail(j,128).bitmap.pixels==Bytes({0,0,0,255}));
    Bytes b(128);add(b,bytes("DICM"));
    auto tag=[&](unsigned g,unsigned e,std::string_view vr,Bytes value){
        word(b,g,2);word(b,e,2);add(b,bytes(vr));word(b,unsigned(value.size()),2);add(b,value);
    };
    tag(2,16,"UI",bytes("1.2.840.10008.1.2.4.70"));
    tag(40,2,"US",{3,0});tag(40,4,"CS",bytes("RGB "));tag(40,6,"US",{1,0});
    tag(40,8,"IS",bytes("2 "));tag(40,16,"US",{1,0});tag(40,17,"US",{2,0});
    tag(40,256,"US",{8,0});tag(40,257,"US",{8,0});tag(40,258,"US",{7,0});
    add(b,{224,127,16,0,'O','B',0,0,255,255,255,255,254,255,0,224,0,0,0,0});
    Bytes jpg{255,216},dc(18);dc[1]=1;marker(jpg,196,dc);
    marker(jpg,195,Bytes{8,0,1,0,2,3,'R',17,0,'G',17,0,'B',17,0});
    marker(jpg,218,Bytes{3,'R',0,'G',0,'B',0,1,0,0});add(jpg,{3,255});
    if(jpg.size()%2)jpg.insert(jpg.end()-1,255);
    for(unsigned frame=0;frame<2;++frame){
        add(b,{254,255,0,224});word(b,unsigned(jpg.size()));add(b,jpg);
        add(b,{254,255,0,224,2,0,0,0,217,0});
    }
    add(b,{254,255,221,224,0,0,0,0});
    auto scene=parse_scene(b);
    check(scene.pages==2);
    for(unsigned page=0;page<2;++page)check(scene.draw(page,0).pixels==Bytes({128,128,128,255,128,128,128,255}));
}
void astronomy(){
    auto data=bytes("<xisf version='1.0'><Image geometry='2:1:2:3' sampleFormat='UInt8' "
        "location='attachment:512:12' compression='lz4:12' subblocks='3,3:6,6:3,3'/></xisf>");
    auto b=bytes("XISF0100");word(b,unsigned(data.size()));word(b,0);add(b,data);b.resize(512);
    add(b,{11,12,13,14,21,22,23,24,31,32,33,34});
    auto stack=parse_scene(b);
    check(stack.pages==2);
    check(stack.draw(1,0).pixels==Bytes({33,23,13,255,34,24,14,255}));
    check(stack.draw(0,0).pixels==Bytes({31,21,11,255,32,22,12,255}));
    Bytes fits;
    auto unit=[&](std::initializer_list<const char*> cards){
        for(auto c:cards){auto pos=fits.size();add(fits,bytes(c));fits.resize(pos+80,32);}
        fits.resize((fits.size()+2879)/2880*2880,32);
    };
    unit({"SIMPLE  = T","BITPIX  = 8","NAXIS   = 0","END"});
    unit({"XTENSION= 'BINTABLE'","BITPIX  = 8","NAXIS   = 2","NAXIS1  = 8","NAXIS2  = 2",
          "PCOUNT  = 52","GCOUNT  = 1","TTYPE1  = 'COMPRESSED_DATA'","TFORM1  = '1PB'",
          "ZIMAGE  = T","ZBITPIX = 16","ZNAXIS  = 2","ZNAXIS1 = 10","ZNAXIS2 = 3",
          "ZTILE1  = 5","ZTILE2  = 3","ZCMPTYPE= 'HCOMPRESS_1'","END"});
    for(unsigned i=0;i<2;++i){be(fits,26);be(fits,26*i);}
    for(unsigned i=0;i<2;++i){
        add(fits,{221,153});be(fits,3);be(fits,5);be(fits,1);
        be(fits,i?0u:~0u);be(fits,i?32u:unsigned(-32));be(fits,0);
    }
    auto im=decode_image(fits);
    check(im.width==10&&im.height==3);
    for(unsigned i=0;i<30;++i)check(im.pixels[i*4]==(i%10<5?0:255));
    check(decode_thumbnail(fits,128).bitmap.pixels==im.pixels);
    fits.back()=16;
    reject([&]{decode_image(fits);});
}
void geotiff(){
    Bytes b;word(b,0x2a4949);word(b,8);word(b,10,2);
    auto field=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        word(b,id,2);word(b,type,2);word(b,n);word(b,v);
    };
    field(256,2);field(257,1);field(258,134,3,3);field(259,1,3);field(262,2,3);
    field(273,140);field(277,3,3);field(278,1);field(279,6);field(42113,0x203020,2,4);word(b,0);
    add(b,{8,0,8,0,8,0,0,0,0,0,12,83});
    check(decode_image(b).pixels==Bytes({0,0,0,0,83,12,0,255}));
}
}
int main(){
    try{
        camera();photos();medical();astronomy();geotiff();
        std::cout<<"Stage 84 passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
