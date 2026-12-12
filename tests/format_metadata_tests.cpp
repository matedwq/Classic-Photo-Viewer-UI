#include "image_properties.hpp"
#include "format_metadata.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace cpv;using F=PropertyField;using B=std::vector<std::uint8_t>;
void require(bool b,const char* m){if(!b)throw std::runtime_error(m);}
std::string value(const ImageProperties& p,F f){for(auto& s:p.sections())for(auto& r:s.rows)if(r.field==f)return r.value;return {};}
ImageProperties inspect(const B& b){return inspect_image_properties(b,{"wrong.jpg","","","","",b.size()},3,2);}
void append(B& a,const B& b){a.insert(a.end(),b.begin(),b.end());}
void be(B& b,unsigned v,unsigned n){for(unsigned i=n;i;--i)b.push_back(static_cast<std::uint8_t>(v>>(8*(i-1))));}
B chunk(const char* t,const B& d){
    B b;be(b,static_cast<unsigned>(d.size()),4);b.insert(b.end(),t,t+4);append(b,d);
    unsigned crc=0xffffffffu;for(std::size_t i=4;i<b.size();++i){crc^=b[i];for(unsigned j=0;j<8;++j)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
    be(b,crc^0xffffffffu,4);return b;
}
B png(bool bad=false,bool animated=false){
    B b{137,80,78,71,13,10,26,10};
    append(b,chunk("IHDR",{0,0,0,3,0,0,0,2,8,2,0,0,0}));
    auto g=chunk("gAMA",{0,0,177,143});if(bad)g.back()^=1;append(b,g);
    append(b,chunk("pHYs",{0,0,46,35,0,0,46,35,1})); // 11811 px/m.
    append(b,chunk("sRGB",{0}));append(b,chunk("tRNS",{0,1,0,2,0,3}));
    if(animated){
        append(b,chunk("acTL",{0,0,0,2,0,0,0,3}));
        B f;be(f,0,4);be(f,3,4);be(f,2,4);be(f,0,4);be(f,0,4);be(f,1,2);be(f,10,2);append(f,{0,0});
        append(b,chunk("fcTL",f));append(b,chunk("IDAT",{1}));
        f[3]=1;f[21]=2;append(b,chunk("fcTL",f));append(b,chunk("fdAT",{0,0,0,2,1}));
    }else append(b,chunk("IDAT",{1}));
    append(b,chunk("IEND",{}));return b;
}
void segment(B& b,unsigned marker,const B& d){b.push_back(255);b.push_back(static_cast<std::uint8_t>(marker));be(b,static_cast<unsigned>(d.size()+2),2);append(b,d);}
B jpeg(bool adobe=false){
    B b{255,216};
    if(adobe)segment(b,0xee,{'A','d','o','b','e',0,100,0,0,0,0,0});
    else segment(b,0xe0,{'J','F','I','F',0,1,2,1,1,44,1,44,0,0});
    segment(b,0xc0,{8,0,2,0,3,3,1,0x22,0,2,0x11,1,3,0x11,1});
    B icc(128);icc[3]=128;icc[36]='a';icc[37]='c';icc[38]='s';icc[39]='p';
    for(unsigned i:{2u,1u}){
        B part{'I','C','C','_','P','R','O','F','I','L','E',0,static_cast<std::uint8_t>(i),2};
        auto off=(i-1)*64;part.insert(part.end(),icc.begin()+off,icc.begin()+off+64);segment(b,0xe2,part);
    }
    append(b,{255,217});return b;
}
B gif(){
    B b{'G','I','F','8','9','a',3,0,2,0,128,0,0,0,0,0,255,255,255};
    append(b,{0x21,0xff,11,'N','E','T','S','C','A','P','E','2','.','0',3,1,2,0,0});
    for(unsigned i:{1u,2u}){
        append(b,{0x21,0xf9,4,static_cast<std::uint8_t>(i==1?1:0),static_cast<std::uint8_t>(i*10),0,0,0});
        append(b,{0x2c,0,0,0,0,3,0,2,0,static_cast<std::uint8_t>(i==1?64:0),2,1,0,0});
    }
    b.push_back(0x3b);return b;
}
int main(){try{
    auto a=inspect(png());require(value(a,F::gamma)=="0.45455"&&value(a,F::dpi)=="299.9994 x 299.9994"&&value(a,F::alpha)=="tRNS transparency declared"&&value(a,F::profile)=="sRGB","PNG options");
    require(value(inspect(png(true)),F::gamma).empty(),"bad gamma CRC");
    auto p=inspect(png(false,true));require(value(p,F::frame_count)=="2"&&value(p,F::duration)=="300 ms per play"&&value(p,F::loops)=="3 total plays","APNG metadata");
    auto j=inspect(jpeg());require(value(j,F::color_model)=="YCbCr"&&value(j,F::chroma)=="4:2:0"&&value(j,F::dpi)=="300 x 300"&&value(j,F::profile)=="ICC profile embedded","JPEG metadata");
    auto r=inspect(jpeg(true));require(value(r,F::color_model)=="RGB"&&value(r,F::chroma).empty(),"Adobe RGB");
    auto g=inspect(gif());require(value(g,F::frame_count)=="2"&&value(g,F::duration)=="300 ms per play"&&value(g,F::loops)=="2 additional repeats"&&value(g,F::bit_depth)=="1 bits per palette index"&&value(g,F::scan)=="Mixed"&&value(g,F::alpha)=="Transparent index declared","GIF animation");
    unsigned cases=6;
    for(const auto& b:{png(),png(false,true),jpeg(),gif()})for(std::size_t n=0;n<b.size();++n){
        ImageProperties q;inspect_format_metadata(q,std::span<const std::uint8_t>(b).first(n));++cases;
    }
    std::cout<<"Native technical format metadata "<<cases<<" bounded cases PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
