#include "benchmark_encode.hpp"
#include <cstdlib>

namespace cpv::bench::encode {
namespace {
// Orthonormal 8-point DCT scaled by 256. Integer rounding is part of CPV-2.
constexpr int basis[8][8]={
    {91,91,91,91,91,91,91,91},{126,106,71,25,-25,-71,-106,-126},
    {118,49,-49,-118,-118,-49,49,118},{106,-25,-126,-71,71,126,25,-106},
    {91,-91,-91,91,91,-91,-91,91},{71,-126,25,106,-106,-25,126,-71},
    {49,-118,118,-49,-49,118,-118,49},{25,-71,106,-126,126,-106,71,-25}};
constexpr unsigned zig[]={0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,
    41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,
    44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
using Block=std::array<int,64>;
Block transform(const Block& input){
    Block tmp{},out{};
    if(std::all_of(input.begin()+1,input.end(),[&](int n){return n==input[0];})){
        out[0]=input[0];return out;
    }
    for(int y=0;y<8;++y)for(int u=0;u<8;++u)
        for(int k=0;k<8;++k)tmp[y*8+u]+=input[y*8+k]*basis[u][k];
    for(int k=0;k<64;++k){
        auto pos=zig[k];
        int v=0;
        for(unsigned j=0;j<8;++j)v+=tmp[j*8+pos%8]*basis[pos/8][j];
        int q=65536*(8+k/3);
        out[k]=(v+(v<0?-q/2:q/2))/q;
    }
    return out;
}
void amplitude(Bits& b,int v,unsigned n){b.msb(unsigned(v<0?v-1:v),n);}
void ac(Bits& b,const Block& block){
    unsigned run=0;
    for(unsigned i=1;i<64;++i){
        int v=block[i];
        if(!v){++run;continue;}
        while(run>=16){b.msb(1,8);run-=16;}
        auto n=std::bit_width(unsigned(std::abs(v)));
        b.msb(1+10*run+n,8);amplitude(b,v,n);run=0;
    }
    if(run)b.msb(0,8);
}
void finish_scan(Bytes& out,Bits& b){
    if(b.used)b.msb(255,8-b.used);
    for(auto x:b.b){out.push_back(x);if(x==255)out.push_back(0);}
}
}
Bytes jpeg(const Source& s,bool progressive){
    Bytes out{255,216,255,219,0,67,0};
    for(int i=0;i<64;++i)out.push_back(std::uint8_t(8+i/3));
    out.insert(out.end(),{255,std::uint8_t(progressive?194:192),0,17,8});
    be(out,s.h,2);be(out,s.w,2);out.push_back(3);
    for(unsigned i=1;i<=3;++i){out.push_back(std::uint8_t(i));out.push_back(!progressive&&i==1?34:17);out.push_back(0);}
    // Canonical fixed lengths shared by the three components.
    out.insert(out.end(),{255,196,0,210,0});
    for(int k=1;k<=16;++k)out.push_back(k==4?12:0);
    for(unsigned i=0;i<12;++i)out.push_back(std::uint8_t(i));
    out.push_back(16);
    for(int k=1;k<=16;++k)out.push_back(k==8?162:0);
    out.insert(out.end(),{0,240});
    for(int i=0;i<16;++i)for(int j=1;j<=10;++j)out.push_back(std::uint8_t(16*i+j));
    out.insert(out.end(),{255,218,0,12,3,1,0,2,0,3,0,0,std::uint8_t(progressive?0:63),0});
    Bits interleaved,planes[3];
    int dc[3]{};
    auto emit=[&](int i,const Block& block){
        auto q=transform(block);
        auto delta=q[0]-dc[i];dc[i]=q[0];
        auto n=std::bit_width(unsigned(std::abs(delta)));
        interleaved.msb(n,4);amplitude(interleaved,delta,n);
        ac(progressive?planes[i]:interleaved,q);
    };
    const int factor=progressive?1:2;
    for(int y=0;y<s.h;y+=8*factor){
        poll(s.stop);
        for(int x=0;x<s.w;x+=8*factor){
            Block cb{},cr{};
            for(int j=0;j<factor;++j)for(int i=0;i<factor;++i){
                Block luma{};
                for(int k=0;k<64;++k){
                    int col=i*8+k%8,row=j*8+k/8;
                    auto c=s.pixel(x+col,std::min(s.h-1,y+row));
                    luma[k]=((77*c.r+150*c.g+29*c.b+128)>>8)-128;
                    int pos=row/factor*8+col/factor;
                    cb[pos]+=-43*c.r-85*c.g+128*c.b;
                    cr[pos]+=128*c.r-107*c.g-21*c.b;
                }
                emit(0,luma);
            }
            int shift=progressive?8:10;
            for(auto& c:cb)c=(c+(1<<(shift-1)))>>shift;
            for(auto& c:cr)c=(c+(1<<(shift-1)))>>shift;
            emit(1,cb);emit(2,cr);
        }
    }
    finish_scan(out,interleaved);
    if(progressive)for(int i=0;i<3;++i){
        out.insert(out.end(),{255,218,0,8,1,std::uint8_t(i+1),0,1,63,0});
        finish_scan(out,planes[i]);
    }
    out.insert(out.end(),{255,217});return out;
}
}
