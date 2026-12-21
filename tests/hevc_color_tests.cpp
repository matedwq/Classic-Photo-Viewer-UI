#include "hevc_color.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned cases=0,bad=0;
    for(unsigned depth:{8u,10u,12u})for(bool full:{false,true}){
        unsigned s=1u<<(depth-8),max=(1u<<depth)-1,mid=1u<<(depth-1);
        unsigned black=full?0:16*s,white=full?max:235*s;
        for(unsigned matrix:{1u,2u,5u,6u,9u})for(unsigned loc=0;loc<6;++loc){
            HevcVisiblePicture p;p.bit_depth=depth;p.chroma=1;
            p.planes[0]={2,2,{static_cast<std::uint16_t>(black),static_cast<std::uint16_t>(white),
                             static_cast<std::uint16_t>(black),static_cast<std::uint16_t>(white)}};
            p.planes[1]={1,1,{static_cast<std::uint16_t>(mid)}};p.planes[2]=p.planes[1];
            HevcColorConfig c{matrix,loc,2,2,full};
            auto im=hevc_to_bgra(p,c);
            for(unsigned i=0;i<4;++i){
                for(unsigned j=0;j<3;++j)if(im.pixels[i*4+j]!=(i%2?255:0))return 1;
                if(im.pixels[i*4+3]!=255)return 1;
            }
            p.chroma=0;p.planes[1]={};p.planes[2]={};
            if(hevc_to_bgra(p,c).pixels!=im.pixels)return 1;
            ++cases;
        }
    }
    {
        HevcVisiblePicture ramp;ramp.bit_depth=10;ramp.chroma=1;
        ramp.planes[0].width=12;ramp.planes[0].height=36;
        for(unsigned k=0;k<432;++k)ramp.planes[0].samples.push_back((k*17u)%1024);
        for(unsigned c:{1u,2u})ramp.planes[c]={6,18,std::vector<std::uint16_t>(108,c==1?432:560)};
        for(auto transfer:{13u,16u,18u}){
            HevcColorConfig cfg{9,0,9,transfer,false,true};
            auto full=hevc_to_bgra(ramp,cfg);
            auto small=hevc_to_bgra(ramp,cfg,2,4);
            if(small.width!=3||small.height!=9)return 1;
            for(unsigned i=0;i<27;++i)for(unsigned c=0;c<4;++c){
                unsigned total=0;
                for(unsigned k=0;k<16;++k)
                    total+=full.pixels[((i/3*4+k/4)*12+i%3*4+k%4)*4+c];
                if(small.pixels[i*4+c]!=(total+8)/16)return 1;
            }
        }
    }
    HevcVisiblePicture p;p.bit_depth=8;p.chroma=1;
    p.planes[0]={4,2,{128,128,128,128,128,128,128,128}};
    p.planes[1]={2,1,{16,240}};p.planes[2]={2,1,{128,128}};
    auto l=hevc_to_bgra(p,{6,0,2,2,false}),c=hevc_to_bgra(p,{6,1,2,2,false});
    if(l.pixels==c.pixels||l.pixels[4]<=c.pixels[4]||l.pixels[0]!=0||l.pixels[12]!=255)return 1;
    auto cfg=hevc_vui_color({});if(cfg.matrix!=2||cfg.full_range||cfg.location)return 1;
    HevcVui v;v.signal_present=v.color_present=v.full_range=v.chroma_location_present=true;
    v.matrix=9;v.transfer=14;v.primaries=9;v.chroma_top=v.chroma_bottom=5;
    cfg=hevc_vui_color(v);
    if(cfg.matrix!=9||!cfg.full_range||cfg.location!=5||cfg.transfer!=14||cfg.primaries!=9)return 1;
    auto reject=[&](auto f){try{f();}catch(const std::runtime_error&){++bad;return;}throw std::runtime_error("bad color accepted");};
    reject([&]{hevc_to_bgra(p,{10,0,2,2,false});});
    reject([&]{hevc_to_bgra(p,{1,6,2,2,false});});
    reject([&]{hevc_to_bgra(p,{9,0,9,16,false});});
    reject([&]{hevc_to_bgra(p,{9,0,9,18,false});});
    reject([&]{auto q=p;q.bit_depth=14;hevc_to_bgra(q);});
    reject([&]{auto q=p;q.planes[1].samples.pop_back();hevc_to_bgra(q);});
    reject([&]{auto q=p;q.planes[0].samples[0]=256;hevc_to_bgra(q);});
    reject([&]{auto q=p;q.chroma=0;hevc_to_bgra(q);});
    reject([&]{auto q=v;q.chroma_top=1;hevc_vui_color(q);});
    reject([&]{auto q=v;q.field_seq=true;hevc_vui_color(q);});
    // Neutral reference patches, BT.2100 to the SDR viewing surface.
    for(auto [transfer,expected]:{std::pair{16u,186},std::pair{18u,137}}){
        HevcVisiblePicture gray;gray.bit_depth=10;gray.chroma=1;
        gray.planes[0]={2,2,{0,512,520,1023}};
        gray.planes[1]=gray.planes[2]={1,1,{512}};
        const auto img=hevc_to_bgra(gray,{9,0,9,transfer,true,true});
        for(unsigned c=0;c<3;++c){
            int value=img.pixels[(transfer==16?8:4)+c];
            if(img.pixels[c]||img.pixels[12+c]<252||std::abs(value-expected)>2)
                throw std::runtime_error("HDR patch mismatch "+std::to_string(value));
        }
    }
    std::cout<<"HEVC BGRA "<<cases<<" range/matrix/depth/siting cases; 10 invalid rejected PASS\n";
    return cases==180&&bad==10?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
