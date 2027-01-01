// Independent constant-block 12-bit YCbCr grid. Quantization entries
// select the source codes, so no JPEG encoder or reference decoder is used.
#include "scene.hpp"
#include "thumbnail_test_fixtures.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
using namespace thumbnail_fixture;

namespace {
Bytes colour(std::array<int,3> levels){
    Bytes jpeg{255,216},frame{12,0,8,0,8,3},tables;
    unsigned bits=0;
    for(unsigned k=0;k<3;++k){
        const int dc=levels[k]-2048;
        const unsigned scale=8*std::abs(dc);
        tables.insert(tables.end(),{uint8_t(16+k),uint8_t(scale>>8),uint8_t(scale)});
        for(int j=1;j<64;++j)tables.insert(tables.end(),{0,1});
        frame.insert(frame.end(),{uint8_t(k+1),17,uint8_t(k)});
        // One category-1 code, one signed amplitude bit and an AC EOB.
        bits=bits*8+(dc>0?2:0);
    }
    marker(jpeg,0xdb,tables);
    marker(jpeg,0xc1,frame);
    Bytes codes(36);codes[1]=codes[17]=codes[19]=1;codes[18]=16;
    marker(jpeg,0xc4,codes);
    marker(jpeg,0xda,Bytes{3,1,0,2,0,3,0,0,63,0});
    jpeg.insert(jpeg.end(),{uint8_t(bits>>1),uint8_t(127+128*(bits&1)),255,217});
    Bytes file{139,74,78,71,13,10,26,10};
    chunk(file,"JHDR",{0,0,0,8,0,0,0,8,10,12,8,0,0,0,0,0});
    chunk(file,"JDAT",jpeg);
    chunk(file,"IEND",{});
    return file;
}
}

int main()try{
    unsigned checks=0;
    for(int y:{1,7,16,1023,2047,2049,2055,3072,4081,4095})
    for(int u:{-1023,-511,-8,-1,1,7,511,1023})
    for(int v:{-1023,-511,-8,-1,1,7,511,1023}){
        // Fixed decimal coefficients, then a single integer rounding.
        auto sample=[y](int64_t shift){
            int64_t z=std::clamp<int64_t>(1000000ll*y+shift,0,4095000000ll);
            return uint8_t((z*255+2047500000ll)/4095000000ll);
        };
        const uint8_t expected[]={sample(1772000ll*u),sample(-344136ll*u-714136ll*v),sample(1402000ll*v),255};
        auto input=colour({y,2048+u,2048+v});
        auto s=cpv::parse_scene(input);
        for(unsigned edge:{8,4,2,1}){
            auto image=s.draw(0,edge);
            if(image.width!=edge||image.height!=edge||image.pixels.size()!=edge*edge*4)return 2;
            for(size_t i=0;i<image.pixels.size();++i){
                if(image.pixels[i]!=expected[i%4]){
                    std::cerr<<y<<" "<<u<<" "<<v<<" edge "<<edge<<" channel "<<(i%4)<<"\n";
                    return 3;
                }
            }
            ++checks;
        }
    }
    std::cout<<checks<<" high-precision JNG comparisons passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 4;}
