#include "heif_icc.hpp"
#include "heif_parallel.hpp"
#include "heif_direct.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <map>

namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
using Triple=std::array<double,3>;
void check(bool valid){if(!valid)throw HeifUnsupported("HEIF invalid or unsupported RGB ICC profile");}
unsigned be(Bytes b,std::size_t off,unsigned n=4){
    check(off<=b.size()&&n<=b.size()-off);
    unsigned x=0;
    for(unsigned j=0;j<n;++j)x=x*256+b[off+j];
    return x;
}
double fixed(Bytes b,unsigned off){
    return std::bit_cast<std::int32_t>(be(b,off))/65536.;
}
Triple xyz(Bytes b){
    check(b.size()==20&&be(b,0)==fourcc('X','Y','Z',' ')&&!be(b,4));
    return {fixed(b,8),fixed(b,12),fixed(b,16)};
}
template<unsigned N=256>
std::array<double,N> trc(Bytes b){
    std::array<double,N> table{};
    check(!be(b,4));
    auto type=be(b,0);
    if(type==fourcc('p','a','r','a')){
        const auto fn=be(b,8,2);
        constexpr unsigned counts[]{1,3,4,5,7};
        check(fn<=4&&!be(b,10,2)&&b.size()==12+4*counts[fn]);
        double p[7]{};
        for(unsigned i=0;i<counts[fn];++i)p[i]=fixed(b,12+4*i);
        const auto [g,a,bias,c,d,e,f]=p;
        check(g>0&&g<=10&&(!fn||a>0));
        for(unsigned i=0;i<N;++i){
            const double x=double(i)/(N-1);
            if(!fn)table[i]=std::pow(x,g);
            else if(fn<3)table[i]=std::pow(std::max(0.,a*x+bias),g)+c;
            else table[i]=x>=d?std::pow(a*x+bias,g)+e:c*x+f;
        }
    }else{
        check(type==fourcc('c','u','r','v'));
        const unsigned n=be(b,8);
        check(n<=65536&&b.size()==12+2*n);
        for(unsigned i=0;i<N;++i){
            const double x=double(i)/(N-1);
            if(!n)table[i]=x;
            else if(n==1)table[i]=std::pow(x,be(b,12,2)/256.);
            else{
                unsigned lo=i*(n-1)/(N-1),hi=std::min(lo+1,n-1);
                table[i]=std::lerp(double(be(b,12+2*lo,2)),double(be(b,12+2*hi,2)),x*(n-1)-lo)/65535.;
            }
        }
    }
    for(unsigned i=0;i<N;++i)check(table[i]>=-0.001&&table[i]<=1.001&&(!i||table[i]+1e-5>=table[i-1]));
    return table;
}
std::uint8_t encode(double v){
    static const auto lut=[]{
        std::array<std::uint8_t,32769> a{};
        for(unsigned i=0;i<a.size();++i){
            const double x=i/32768.;
            a[i]=static_cast<std::uint8_t>(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)+.5);
        }
        return a;
    }();
    return lut[unsigned(std::clamp(v,0.,1.)*32768+.5)];
}
}
template<unsigned N>
static void matrix(Bytes b,bool gray,bool allow_matrix_fallback,
        std::array<std::array<double,N>,3>& curves,std::array<Triple,3>& columns){
    const auto size=be(b,0);
    if(size<b.size()&&b.size()-size<=3&&std::ranges::all_of(b.subspan(size),[](auto c){return c==0;}))
        b=b.first(size);
    check(b.size()>=132&&be(b,0)==b.size()&&(b[8]==2||b[8]==4)&&
        (be(b,12)==fourcc('m','n','t','r')||be(b,12)==fourcc('s','c','n','r'))&&
        be(b,16)==(gray?fourcc('G','R','A','Y'):fourcc('R','G','B',' '))&&be(b,20)==fourcc('X','Y','Z',' ')&&be(b,36)==fourcc('a','c','s','p'));
    const unsigned n=be(b,128);
    check(n<=256&&132+12*n<=b.size());
    std::map<unsigned,Bytes> tags;
    for(unsigned i=0;i<n;++i){
        const unsigned base=132+12*i,tag=be(b,base),off=be(b,base+4),len=be(b,base+8);
        check(off>=132+12*n&&off%4==0&&off<=b.size()&&len>=8&&len<=b.size()-off);
        if(!allow_matrix_fallback)check((tag>>8)!=(fourcc('A','2','B','0')>>8)&&(tag>>8)!=(fourcc('D','2','B','0')>>8));
        check(tags.emplace(tag,b.subspan(off,len)).second);
    }
    auto get=[&](unsigned tag){auto t=tags.find(tag);check(t!=tags.end());return t->second;};
    if(gray){
        curves[0]=trc<N>(get(fourcc('k','T','R','C')));
        columns[0]={1.,1.,1.};return;
    }
    // D50 XYZ to linear sRGB, including chromatic adaptation to D65.
    constexpr double m[3][3]={{3.1338561,-1.6168667,-.4906146},{-.9787684,1.9161415,.0334540},{.0719453,-.2289914,1.4052427}};
    Triple white{};
    for(unsigned c=0;c<3;++c){
        const char key="rgb"[c];
        const auto column=xyz(get(fourcc(key,'X','Y','Z')));
        curves[c]=trc<N>(get(fourcc(key,'T','R','C')));
        for(unsigned j=0;j<3;++j){
            check(std::abs(column[j])<4.);
            const double v=m[j][0]*column[0]+m[j][1]*column[1]+m[j][2]*column[2];
            white[j]+=v;
            columns[c][j]=v;
        }
    }
    for(double x:white)check(std::abs(x-1)<.025);
}
void read_matrix_icc(MatrixIcc& dst,Bytes b,bool gray){
    matrix<4097>(b,gray,false,dst.curves,dst.columns);
}
void heif_icc_to_srgb(Image& im,Bytes bytes,const HeifColor* profile,unsigned workers,bool allow_matrix_fallback){
    if(!profile)return;
    const auto& range=profile->profile;
    check(range.offset<=bytes.size()&&range.size<=bytes.size()-range.offset&&range.size<=4*1024*1024);
    auto b=bytes.subspan(range.offset,range.size);
    std::array<std::array<double,256>,3> curves{};
    std::array<Triple,3> columns{};
    matrix<256>(b,false,allow_matrix_fallback,curves,columns);
    std::array<std::array<Triple,256>,3> linear{};
    for(unsigned c=0;c<3;c++)for(unsigned i=0;i<256;++i)for(unsigned j=0;j<3;++j)
        linear[c][i][j]=columns[c][j]*curves[c][i];
    check(im.pixels.size()%4==0);
    constexpr std::size_t chunk=4*65536;
    if(im.pixels.size()<4*512*1024)workers=1;
    heif_parallel_for(0,(im.pixels.size()+chunk-1)/chunk,workers,[&](std::size_t part){
        const auto end=std::min(im.pixels.size(),(part+1)*chunk);
        for(std::size_t i=part*chunk;i<end;i+=4){
            auto p=im.pixels.data()+i;
            const auto& r=linear[0][p[2]];const auto& g=linear[1][p[1]];const auto& blue=linear[2][p[0]];
            for(unsigned j=0;j<3;++j)p[2-j]=encode(r[j]+g[j]+blue[j]);
        }
    });
}
}
