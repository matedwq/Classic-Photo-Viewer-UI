#include "dng.hpp"
#include "raw.hpp"
#include "raw_jpeg.hpp"
#include "deflate.hpp"
#ifndef CPV_DNG_CORE_ONLY
#include "image_decode.hpp"
#include "image_properties.hpp"
#include "thumbnail_decode.hpp"
#include "thumbnail_test_fixtures.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <source_location>
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void check(bool ok, std::source_location at=std::source_location::current()){if(!ok)throw std::runtime_error("DNG test mismatch "+std::to_string(at.line()));}
void reject(const Bytes& b){
    try{decode_dng(b);}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Expected DNG rejection");
}
struct Writer {
    Bytes bytes;bool le;
    void put(unsigned v,unsigned n){
        for(unsigned i=0;i<n;++i)bytes.push_back(std::uint8_t(v>>(8*(le?i:n-1-i))));
    }
    void field(unsigned t,unsigned x,unsigned type=4){
        put(t,2);put(type,2);put(1,4);if(type==3){put(x,2);put(0,2);}else put(x,4);
    }
};
struct Bits {
    Bytes bytes;
    unsigned left=0,acc=0;
    void put(unsigned x,unsigned n){
        acc=(acc<<n)|x;left+=n;
        while(left>=8){left-=8;bytes.push_back(std::uint8_t(acc>>left));}
    }
    void end(){if(left)put(0,8-left);}
};
Bytes fixture(bool le,unsigned depth,unsigned pattern,unsigned orientation,unsigned comp=1){
    Writer w{{},le};
    w.put(le?0x4949:0x4d4d,2);w.put(42,2);w.put(8,4);
    unsigned count=15;
    w.put(count,2);
    w.field(256,5);w.field(257,4);w.field(258,depth,3);w.field(259,comp,3);
    w.field(262,32803,3);w.field(273,14+12*count);w.field(274,orientation,3);
    w.field(277,1,3);w.field(278,4);
    Bytes payload;
    const unsigned max=(1u<<depth)-1;
    const unsigned colors[]{0,1,1,2};
    for(unsigned y=0;y<4;++y){
        Bits line;
        for(unsigned x=0;x<5;++x){
            auto c=colors[((y%2)*2+x%2)^pattern];
            auto v=c==0?max:c==1?(max+1)/2:1;
            if(depth==16&&le)v=((v&255)<<8)|(v>>8);
            line.put(v,depth);
        }
        line.end();
        if(comp==32773)payload.push_back(std::uint8_t(line.bytes.size()-1));
        payload.insert(payload.end(),line.bytes.begin(),line.bytes.end());
    }
    if(comp==8||comp==32946)payload=deflate::encode_zlib(payload);
    if(comp==5){
        Bits codes;codes.put(256,9);for(auto v:payload)codes.put(v,9);
        codes.put(257,9);codes.end();payload=codes.bytes;
    }
    w.field(279,unsigned(payload.size()));
    w.put(33421,2);w.put(3,2);w.put(2,4);w.put(2,2);w.put(2,2);
    w.put(33422,2);w.put(1,2);w.put(4,4);
    for(unsigned i=0;i<4;++i)w.put(colors[i^pattern],1);
    w.put(50706,2);w.put(1,2);w.put(4,4);w.put(1,1);w.put(4,1);w.put(0,2);
    w.field(50714,1);w.field(50717,max);w.put(0,4);
    check(w.bytes.size()==14+12*count);
    w.bytes.insert(w.bytes.end(),payload.begin(),payload.end());
    return w.bytes;
}
void lossless(){
    // One 3x2 12-bit component. The DC tree contains only symbol 1 (code 0).
    // Six positive unit differences exercise all spatial predictors.
    Bytes b{255,216,255,196,0,20,0,1};
    b.insert(b.end(),15,0);b.push_back(1);
    b.insert(b.end(),{255,195,0,11,12,0,2,0,3,1,1,17,0,255,218,0,8,1,1,0,1,0,0,85,95,255,217});
    for(unsigned pred=1;pred<=7;++pred){
        b[b.size()-7]=std::uint8_t(pred);
        auto d=raw::lossless_jpeg(b,3,2,12);
        check(d.size()==6&&d[0]==2049&&d[1]==2050&&d[2]==2051&&d[3]==2050);
        check(d[4]==(pred==4?2052:pred==3?2050:2051)&&d[5]==(pred==4?2054:pred==3?2051:2052));
    }
    // Four-row RGB reduction must average each plane independently,
    // preserve the point transform and carry predictors across row groups.
    Bytes rgb(b.begin(), b.begin()+24);
    rgb.insert(rgb.end(), {255,195,0,17,12,0,8,0,8,3,1,17,0,2,17,0,3,17,0,
                           255,218,0,12,3,1,0,2,0,3,0,1,0,1});
    // Three unit differences per pixel: +1, -1, +1.
    for(unsigned i=0;i<16;++i)rgb.insert(rgb.end(),{0x45,0x14,0x51});
    rgb.insert(rgb.end(),{255,217});
    auto reduced=raw::lossless_jpeg(rgb,24,8,12,false,3,false,0,false,true);
    check(reduced.size()==12);
    for(unsigned i=0;i<4;++i){
        unsigned v=8*(1+i/2+i%2);
        check(reduced[3*i]==2048+v&&reduced[3*i+1]==2048-v&&reduced[3*i+2]==2048+v);
    }
    // A complete table (Pentax/Ricoh) is distinct from an oversubscribed one.
    auto full=b;full[5]=21;full[7]=2;full.insert(full.begin()+24,0);
    check(raw::lossless_jpeg(full,3,2,12)==raw::lossless_jpeg(b,3,2,12));
    full[7]=3;
    bool overflow=false;
    try{(void)raw::lossless_jpeg(full,3,2,12);}catch(const std::runtime_error&){overflow=true;}
    check(overflow);
    for(std::size_t i=0;i<b.size();++i){
        try{raw::lossless_jpeg(DngBytes(b).first(i),3,2,12);}
        catch(const std::runtime_error&){continue;}
        check(false);
    }
}
void calibration(){
    auto s=raw::unpack_dng(fixture(true,12,0,1));
    s.bayer=false;s.samples.assign(20,1);
    s.samples[0]=4095;s.samples[4]=2048;s.samples[15]=1024;
    // TL, TR, BL, BR corners under all eight TIFF orientations.
    const unsigned corners[8][4]={{255,188,137,0},{188,255,0,137},{0,137,188,255},{137,0,255,188},
        {255,137,188,0},{137,255,0,188},{0,188,137,255},{188,0,255,137}};
    for(unsigned o=1;o<=8;++o){
        s.orientation=o;auto image=raw::render(s);
        unsigned k=0;
        for(auto p:{0u,image.width-1,20-image.width,19u}){
            check(std::abs(int(image.pixels[p*4])-int(corners[o-1][k++]))<=1);
        }
    }
    s.orientation=1;s.x=1;s.w=3;s.y=1;s.h=2;
    s.samples[6]=101;s.samples[7]=101;
    s.delta_h={0,100,0,0,0};s.delta_v={0,0,0,0};
    auto cropped=raw::render(s);
    check(cropped.width==3&&cropped.height==2&&cropped.pixels[0]==0&&cropped.pixels[4]>0);
    s=raw::unpack_dng(fixture(true,12,0,1));s.camera.neutral={1,.5,.25};
    for(unsigned y=0;y<4;++y)for(unsigned x=0;x<5;++x)
        s.samples[5*y+x]=std::uint16_t(1+(2048>>s.pattern[(y%2)*2+x%2]));
    auto gray=raw::render(s);
    for(unsigned i=0;i<gray.pixels.size();++i)if(i%4!=3)check(gray.pixels[i]==188);
}
#ifndef CPV_DNG_CORE_ONLY
void preview(){
    auto b=fixture(true,8,0,1);
    unsigned p=unsigned(b.size());
    auto jpeg=thumbnail_fixture::jpeg(5,4);
    thumbnail_fixture::le(b,190,p);
    Writer w{{},true};
    w.put(6,2);w.field(254,1);w.field(256,5);w.field(257,4);w.field(259,7,3);
    w.field(273,p+78);w.field(279,unsigned(jpeg.size()));w.put(0,4);
    b.insert(b.end(),w.bytes.begin(),w.bytes.end());
    b.insert(b.end(),jpeg.begin(),jpeg.end());
    check(decode_image(b).pixels==decode_dng(fixture(true,8,0,1)).pixels);
    auto small=decode_thumbnail(b,4);
    check(small.info.path=="dng-jpeg-preview"&&small.bitmap.pixels[0]==128);
    b[p+78]=0;
    check(decode_thumbnail(b,4).info.path=="dng-native");
}
#endif
void wavelet(){
    // Flat four-channel Bayer image. Each wavelet level has three
    // zero high-pass bands and one exact 26-bit end marker per block.
    Writer vc{{},false};
    vc.put(0x56432d35,4);
    auto tag=[&](unsigned k,unsigned v){vc.put(k,2);vc.put(v,2);};
    tag(12,4);tag(20,64);tag(21,64);tag(84,4);tag(106,2);tag(107,2);
    tag(108,1);tag(102,12);tag(109,0x2800);tag(35,16);
    for(unsigned c=0;c<4;++c){
        tag(62,c);tag(48,0);tag(0xa000,8);
        for(unsigned k=0;k<16;++k)vc.put(8192,2);
        for(unsigned k=1;k<=9;++k){
            auto n=16u<<(2*((k-1)/3));
            tag(48,k);tag(53,12);tag(0xa000,(n+57)/32);
            Bits bits;
            for(unsigned j=0;j<n;++j)bits.put(0,1);
            bits.put(0x3114ba3,26);bits.end();
            while(bits.bytes.size()%4)bits.bytes.push_back(0);
            vc.bytes.insert(vc.bytes.end(),bits.bytes.begin(),bits.bytes.end());
        }
    }
    Writer w{{},true};
    constexpr unsigned count=17,model=14+12*count;
    w.put(0x4949,2);w.put(42,2);w.put(8,4);w.put(count,2);
    w.field(256,64);w.field(257,64);w.field(258,16,3);w.field(259,9,3);
    w.field(262,32803,3);w.field(274,1,3);w.field(277,1,3);
    w.field(322,64);w.field(323,64);w.field(324,model+8);w.field(325,unsigned(vc.bytes.size()));
    w.put(33421,2);w.put(3,2);w.put(2,4);w.put(2,2);w.put(2,2);
    w.put(33422,2);w.put(1,2);w.put(4,4);w.put(0x02010100,4);
    w.put(50706,2);w.put(1,2);w.put(4,4);w.put(0x0401,4);
    w.put(50708,2);w.put(2,2);w.put(8,4);w.put(model,4);
    w.field(50714,0);w.field(50717,16383);w.put(0,4);
    check(w.bytes.size()==model);
    w.bytes.insert(w.bytes.end(),{'G','o','P','r','o',' ','X',0});
    w.bytes.insert(w.bytes.end(),vc.bytes.begin(),vc.bytes.end());
    auto s=raw::unpack_dng(w.bytes);
    check(s.samples.size()==4096 && s.samples.front()>1400 && s.samples.front()<1420);
    check(std::all_of(s.samples.begin(),s.samples.end(),[&](auto v){return v==s.samples[0];}));
    check(reduced_dng(w.bytes,8).width==8);
    w.bytes.back()=1;reject(w.bytes);
    w.bytes.pop_back();reject(w.bytes);
}
int main(){
    wavelet();
    calibration();
    lossless();
    unsigned cases=0;
    for(bool le:{false,true})for(unsigned depth:{8,10,12,14,16})
    for(unsigned phase=0;phase<4;++phase)for(unsigned o=1;o<=8;++o)
    for(unsigned compression:{1,5,8,32946,32773}){
        auto b=fixture(le,depth,phase,o,compression);
        check(has_dng_signature(b));
        auto out=decode_dng(b);++cases;
        check(out.width==(o>=5?4:5)&&out.height==(o>=5?5:4));
        for(unsigned p=0;p<80;p+=4)
            check(!out.pixels[p]&&out.pixels[p+1]>=187&&out.pixels[p+1]<=188&&out.pixels[p+2]==255&&out.pixels[p+3]==255);
    }
    auto file=fixture(true,12,0,1);
    for(std::size_t n=0;n<file.size();++n)reject(Bytes(file.begin(),file.begin()+n));
    for(auto [i,val]:std::array<std::pair<unsigned,unsigned>,6>{{{18,0},{66,0},{90,9},{150,3},{190,8},{18,255}}}){
        auto bad=file;bad[i]=std::uint8_t(val);reject(bad);
    }
#ifndef CPV_DNG_CORE_ONLY
    preview();
    auto out=decode_image(file);
    auto thumb=decode_thumbnail(file,8);
    check(thumb.info.format=="DNG"&&thumb.bitmap.pixels==out.pixels);
    auto props=inspect_image_properties(file,{},5,4).copy_all();
    check(props.find("DNG")!=std::string::npos&&props.find("Bayer")!=std::string::npos);
#endif
    std::cout<<cases<<" RAW layouts, SOF3 predictors, partial input and invalid tags PASS\n";
}
