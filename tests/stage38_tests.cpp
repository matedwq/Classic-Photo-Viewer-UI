#include "av1_inverse_transform.hpp"
#include "decode_policy.hpp"
#include "camera_codec.hpp"
#include "plane_range.hpp"
#include "raw.hpp"
#include "jxl.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
#include "stage38_tiles.inc"
using Buffer=std::vector<std::uint8_t>;
void check(bool ok,const char* what){
    if(!ok)throw std::runtime_error(what);
}
template<class F> void rejected(F run){
    try{run();}catch(const std::runtime_error&){return;}
    throw std::runtime_error("bad tile accepted");
}
void plane_limits(){
    for(unsigned n:{1,15,16,31,32,33,47,48,65,127})for(unsigned limit:{255,1023,4095,32768,65534}){
        std::vector<std::uint16_t> storage(n+1,std::uint16_t(limit));
        auto samples=std::span(storage).subspan(1);
        check(!cpv::plane_exceeds(samples,limit),"valid plane");
        for(auto& v:samples){
            v=std::uint16_t(limit+1);
            check(cpv::plane_exceeds(samples,limit),"range check missed a sample");
            v=std::uint16_t(limit);
        }
    }
}
void capture_ranges(){
    using namespace cpv::raw;
    for(unsigned depth:{12u,14u}){
        Sensor s;
        s.depth=depth;
        camera::capture_levels(s,"NEF","NIKON Z fc",1008,16383);
        check(s.black[0]==(depth==12?252:1008)&&s.white[0]==(1u<<depth)-1,"Z fc levels");
        s.black.clear();
        camera::capture_levels(s,"NEF","NIKON D5300",600,16383);
        check(s.black[0]==(depth==12?150:600)&&s.white[0]==(1u<<depth)-1,"D5300 levels");
    }
    Sensor s;
    s.depth=16;
    s.black={255,254,254,255};
    camera::capture_levels(s,"ORF","OM-1MarkII",255,4095);
    check(s.black[1]==254&&s.white[0]==4095,"ordinary OM exposure");
    camera::capture_levels(s,"ORF","OM-1MarkII",1020,16383);
    check(s.black==std::vector<double>{1020,1016,1016,1020}&&s.white[0]==16383,"high-res OM exposure");
    camera::capture_levels(s,"ORF","OM-1MarkII",1020,16383);
    check(s.black[0]==1020,"already scaled OM exposure");
    s.black.clear();
    camera::capture_levels(s,"ORF","OM-3",1016,16383);
    check(s.black[0]==1016,"missing OM maker levels");
}
void transforms(){
    constexpr unsigned widths[]{4,8,16,32,64,4,8,8,16,16,32,32,64,4,16,8,32,16,64};
    constexpr unsigned heights[]{4,8,16,32,64,8,4,16,8,32,16,64,32,16,4,32,8,64,16};
    for(unsigned depth:{8u,10u,12u})for(unsigned size=0;size<19;++size){
        const unsigned w=widths[size],h=heights[size],side=std::max(w,h);
        std::vector<std::int32_t> c(std::min(32u,w)*std::min(32u,h));
        auto decode=[&](bool scalar){
            cpv::ScopedDecodePolicy policy({true,scalar,false});
            std::vector<std::int32_t> out(w*h);
            if(side==4){
                auto a=cpv::av1_inverse_transform4(depth,size,0,false,c);
                std::copy(a.begin(),a.end(),out.begin());
            }else{
                auto fn=side==8?cpv::av1_inverse_transform8:side==16?cpv::av1_inverse_transform16:
                    side==32?cpv::av1_inverse_transform32:cpv::av1_inverse_transform64;
                fn(depth,size,0,c,out);
            }
            return out;
        };
        const int limit=1<<(depth+7);
        for(int value:{-limit,-limit+1,-32767,-4097,-201,-32,-1,0,1,8,31,194,4095,32767,limit-1}){
            c[0]=value;
            check(decode(false)==decode(true),"DC rounding");
        }
        c.back()=-627;
        check(decode(false)==decode(true),"AC fallback");
    }
}
// Four independently framed tiles with padding on the right and bottom.
// Use an odd active size to expose any accidental use of crop width as stride.
Buffer camera(bool color,bool xtrans=false,bool invalid=false){
    const std::span<const std::uint8_t> tile=color?std::span<const std::uint8_t>(rgb):std::span<const std::uint8_t>(gray);
    const unsigned count=color?11:13,table=14+count*12,data=table+32+6+36;
    Buffer b;
    auto put=[&](unsigned v,unsigned n=4){
        for(unsigned i=0;i<n;++i)b.push_back(std::uint8_t(v>>(8*i)));
    };
    auto field=[&](unsigned id,unsigned value,unsigned type=4,unsigned n=1){
        put(id,2);put(type,2);put(n);put(value);
    };
    put(0x2a4949);put(8);put(count,2);
    field(256,29);field(257,25);
    if(color)field(258,table+32,3,3);else field(258,16,3);
    field(259,52546,3);field(262,color?34892:32803,3);field(277,color?3:1,3);
    field(322,16);field(323,16);field(324,table,4,4);field(325,table+16,4,4);
    if(!color){
        field(33421,xtrans?0x60006:0x20002,3,2);
        field(33422,xtrans?table+38:0x02010100,1,xtrans?36:4);
    }
    field(50706,0x0701,1,4);put(0);
    for(unsigned i=0;i<4;++i)put(data+i*unsigned(tile.size()));
    for(unsigned i=0;i<4;++i)put(unsigned(tile.size()));
    for(unsigned i=0;i<3;++i)put(16,2);
    constexpr char pattern[]="110112112110201021112110110112021201";
    for(unsigned i=0;i<36;++i)put(invalid?1:pattern[(i+6)%36]-'0',1);
    check(b.size()==data,"test directory");
    for(unsigned i=0;i<4;++i)b.insert(b.end(),tile.begin(),tile.end());
    return b;
}
void tiles(){
    for(unsigned mode=0;mode<3;++mode){
        auto b=camera(mode==1,mode==2);
        auto s=cpv::raw::unpack_dng(b);
        check(s.w==29&&s.h==25&&s.xtrans==(mode==2)&&s.channels==(mode==1?3u:1u),"DNG geometry");
        for(unsigned y=0;y<25;++y)for(unsigned x=0;x<29;++x)for(unsigned k=0;k<s.channels;++k){
            auto i=((y%16)*16+x%16)*s.channels+k;
            check(s.samples[(y*29+x)*s.channels+k]==128+41*i+5920*k,"DNG tile code");
        }
        auto full=cpv::raw::render(s);
        auto reduced=cpv::raw::render_dng_thumbnail(s,4);
        check(full.width==29&&full.height==25&&reduced.width&&reduced.height,"DNG render");
        b.pop_back();
        rejected([&]{cpv::raw::unpack_dng(b);});
    }
    rejected([]{cpv::raw::unpack_dng(camera(false,true,true));});
    rejected([]{cpv::jxl_sensor(gray,15,16,1,16);});
    rejected([]{cpv::jxl_sensor(gray,16,16,3,16);});
    rejected([]{cpv::jxl_sensor(rgb,16,16,3,12);});
}
}
int main()try{
    plane_limits();capture_ranges();transforms();tiles();
    std::cout<<"AV1 transforms, lossless DNG tiles, X-Trans and malformed inputs passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
