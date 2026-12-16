// P9.1 design probe. The only input is the C++ icon embedded in the viewer.
// No runtime resource files. Optional --export writes scratch BGRA samples.
#include "packed_app_icon.hpp"
#include "p9_toolbar_study.hpp"
#include "deflate.hpp"
#include "png.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using cpv::Image;
using Byte=std::uint8_t;
using View=std::span<const Byte>;
using Frames=std::map<unsigned,Image>;
void check(bool ok) { if(!ok) throw std::runtime_error("icon study invariant"); }
unsigned get(View b, size_t pos, unsigned len=4) {
    check(pos<=b.size() && b.size()-pos>=len);
    unsigned value=0;
    for(unsigned i=0;i<len;++i) value|=unsigned(b[pos+i])<<(8*i);
    return value;
}
Frames originals() {
    namespace app=cpv::packed_app_icon;
    const auto data=cpv::deflate::inflate_zlib(app::data,app::decoded_size);
    const View b=data;
    check(get(b,0)==65536);
    Frames result;
    const auto count=get(b,4,2);
    for(unsigned i=0;i<count;++i) {
        const auto pos=6+16*i;
        if(get(b,pos+6,2)!=32) continue;
        const auto n=b[pos]?unsigned(b[pos]):256u;
        const auto off=get(b,pos+12), bytes=get(b,pos+8);
        check(off<=b.size() && bytes<=b.size()-off && b[pos]==b[pos+1]);
        const auto raw=b.subspan(off,bytes);
        if(n==256) {
            result[n]=cpv::decode_png(raw);
        } else {
            check(get(raw,0)==40 && get(raw,4)==n && get(raw,8)==2*n &&
                  get(raw,14,2)==32 && get(raw,16)==0 && raw.size()>=40+4*n*n);
            auto& im=result[n];
            im={n,n,std::vector<Byte>(4*n*n)};
            for(unsigned y=0;y<n;++y)
                std::copy_n(raw.data()+40+4*n*(n-1-y),4*n,im.pixels.data()+4*n*y);
        }
        check(result[n].width==n && result[n].height==n);
    }
    check(result.size()==6);
    return result;
}

// Symmetric crop marks in master coordinates. The picture itself always
// comes from the original 256 px frame, including its sky and reflections.
struct Color { double b,g,r,a=255; };
Color sample(const Image& photo,double x,double y,double edge) {
    const double u=std::min(x,255-x), v=std::min(y,254-y);
    const double d=std::min({u-18,v-39,(119-u-v)*0.70710678,std::max(39-u,60-v)});
    if(d>=0) {
        if(d<edge) return {162,104,42};
        if(d<edge+0.85) return {244,192,133};
        double t=std::clamp((u+v-78)/41,0.,1.);
        if(y>127) t=std::clamp((198-y+u-26)/-41+.47,0.,1.);
        return {222-52*t,161-43*t,107-44*t};
    }
    if(u<25 || v<46) return {0,0,0,0};
    if(u<26 || v<47) return {190,180,170};
    if(u<37 || v<58) {
        const double c=std::clamp((y-103)/103,0.,1.);
        return {255-19*c,255-24*c,255-28*c};
    }
    const int sx=std::clamp(int(x),38,216),sy=std::clamp(int(y),59,193);
    const auto p=photo.pixels.data()+4*(sy*256+sx);
    return {double(p[0]),double(p[1]),double(p[2])};
}
// Snap thin details in the smaller, optically adjusted mark to whole pixels.
Color compact(const Image& photo,double x,double y,int n) {
    const double u=std::min(x,n-x),v=std::min(y,n-y);
    const int left=std::max(3,int(std::lround(.12*n)));
    const int top=int(std::lround(.205*n)),delta=std::max(1,n/32);
    const int inset=std::max(1,n/24);
    const int reach=std::max(4,int(std::lround(.24*n)));
    const double corner=std::min({u,v-inset,reach+inset+.5-u-v,
                                  std::max(left-u,top-v)});
    if(corner>=0) {
        if(corner<.87) return {156,107,49};
        return {219,158,94};
    }
    if(u<left-1-delta || v<top-1-delta) return {0,0,0,0};
    if(u<left-delta || v<top-delta) return {159,151,145};
    if(u<left || v<top) return {253,253,253};
    const auto sx=int(38+179*(x-left)/(n-2*left));
    const auto sy=int(59+135*(y-top)/(n-2*top));
    const auto p=photo.pixels.data()+4*(sy*256+sx);
    return {double(p[0]),double(p[1]),double(p[2])};
}
Image render(const Frames& frames,unsigned n) {
    if(auto it=frames.find(n);it!=frames.end()) return it->second;
    check(n>=16 && n<=256);
    const auto& photo=frames.at(256);
    Image out{n,n,std::vector<Byte>(n*n*4)};
    // Preserve the greater optical footprint of the original small icons.
    const double scale=1.+.115*std::clamp((128.-n)/64.,0.,1.);
    const double unit=256./(n*scale);
    const int grid=std::max(4,int(std::ceil(unit*2)));
    for(unsigned j=0;j<n;++j) for(unsigned i=0;i<n;++i) {
        std::array<double,4> sum{};
        for(int y=0;y<grid;++y) for(int x=0;x<grid;++x) {
            const double px=i+(x+.5)/grid,py=j+(y+.5)/grid;
            const auto c=n<64?compact(photo,px,py,int(n)):
                sample(photo,127.5+(px-n*.5)*unit,127.+(py-n*.5)*unit,std::max(1.,unit*.46));
            sum[0]+=c.b*c.a; sum[1]+=c.g*c.a; sum[2]+=c.r*c.a; sum[3]+=c.a;
        }
        auto dest=out.pixels.data()+4*(i+n*j);
        if(sum[3]>0) for(int k=0;k<3;++k) dest[k]=Byte(std::lround(sum[k]/sum[3]));
        dest[3]=Byte(std::lround(sum[3]/(grid*grid)));
    }
    return out;
}
}
int main(int argc,char** argv) {
    static_assert(std::size(cpv::study::shapes)==26 && std::size(cpv::study::gradients)==7);
    const bool save=argc==2 && std::string_view(argv[1])=="--export";
    if(argc!=1 && !save) return 2;
    const auto frames=originals();
    for(unsigned n:{16,20,24,28,32,36,40,48,56,64,72,80,96,112,128,144,160,192,256}) {
        const auto im=render(frames,n);
        check(im.width==n && im.height==n && im.pixels.size()==4*n*n);
        check(im.pixels[3]==0 && im.pixels[(n*n/2+n/2)*4+3]==255);
        if(frames.contains(n)) check(im.pixels==frames.at(n).pixels);
        if(save) {
            std::ofstream file("icon-"+std::to_string(n)+".bgra",std::ios::binary);
            file.write(reinterpret_cast<const char*>(im.pixels.data()),std::streamsize(im.pixels.size()));
            file.close(); check(bool(file));
        }
    }
    std::cout<<"Icon study: 6 original frames, 13 additional sizes PASS\n";
}
