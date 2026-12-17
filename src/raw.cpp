#include "raw.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cpv::raw {
namespace {
void verify(bool ok){if(!ok)throw std::runtime_error("Invalid RAW calibration");}
Triple apply3(const Matrix& a,const Triple& b){
    Triple v{};
    for(unsigned r=0;r<3;++r)for(unsigned k=0;k<3;++k)v[r]+=a[3*r+k]*b[k];
    return v;
}
Matrix mul(const Matrix& a,const Matrix& b){
    Matrix out{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<3;++k)out[i*3+j]+=a[3*i+k]*b[k*3+j];
    return out;
}
Matrix inverse(const Matrix& a){
    Matrix b{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        unsigned r=(i+1)%3,s=(i+2)%3,c=(j+1)%3,d=(j+2)%3;
        b[3*j+i]=a[3*r+c]*a[3*s+d]-a[3*r+d]*a[3*s+c];
    }
    double det=a[0]*b[0]+a[1]*b[3]+a[2]*b[6];
    verify(std::abs(det)>1e-12);
    for(double& x:b)x/=det;
    return b;
}
Matrix diagonal(const Triple& a){return {a[0],0,0,0,a[1],0,0,0,a[2]};}
Matrix interpolate(const Matrix& a,const Matrix& b,double t){
    Matrix m{};
    for(unsigned i=0;i<9;++i)m[i]=a[i]+t*(b[i]-a[i]);
    return m;
}
// Map camera neutral to the display white using Bradford chromatic adaptation.
// Estimate the illuminant in chromaticity space, then interpolate dual
// calibrations in reciprocal temperature. This is a display rendering.
Matrix display(const Camera& c){
    constexpr Triple d65{0.95047,1,1.08883};
    constexpr Matrix bradford{.8951,.2664,-.1614,-.7502,1.7135,.0367,.0389,-.0685,1.0296};
    constexpr Matrix rgb{3.2404542,-1.5371385,-.4985314,-.969266,1.8760108,.041556,.0556434,-.2040259,1.0572252};
    auto n=c.neutral;
    Matrix result=identity;
    if(c.matrix){
        Matrix inv{};
        Triple white{};
        double t=0;
        for(unsigned pass=0;pass<6;++pass){
            auto m=mul(diagonal(c.analog),mul(interpolate(c.calibration[0],c.calibration[1],t),
                interpolate(c.color[0],c.color[1],t)));
            inv=inverse(m);
            if(!c.neutral[0])n=apply3(m,d65);
            white=apply3(inv,n);
            double a=c.illuminant[0],b=c.illuminant[1];
            if(!a||!b||a==b)break;
            double sum=white[0]+white[1]+white[2];
            double denom=.1858*sum-white[1];
            if(std::abs(denom)<1e-9)break;
            double v=(white[0]-.332*sum)/denom;
            double temp=std::clamp(((449*v+3525)*v+6823.3)*v+5520.33,1800.,20000.);
            t=std::clamp((1/temp-1/a)/(1/b-1/a),0.,1.);
        }
        auto src=apply3(bradford,white),dst=apply3(bradford,d65);
        for(unsigned i=0;i<3;++i){verify(src[i]>0);dst[i]/=src[i];}
        result=mul(rgb,mul(inverse(bradford),mul(diagonal(dst),mul(bradford,inv))));
    }else if(n[0]){
        for(unsigned i=0;i<3;++i)result[4*i]=1/n[i];
    }else n={1,1,1};
    double scale=*std::max_element(n.begin(),n.end())*std::exp2(c.exposure);
    for(auto& x:result){x*=scale;verify(std::abs(x)<1e6);}
    return result;
}
std::uint8_t srgb(float value){
    static const auto lut=[]{
        std::array<std::uint8_t,16385> a{};
        for(unsigned i=0;i<a.size();++i){
            double x=i/16384.;
            a[i]=static_cast<std::uint8_t>(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)+.5);
        }
        return a;
    }();
    return lut[unsigned(std::clamp(value,0.f,1.f)*16384+.5f)];
}
using Pixel=std::array<float,3>;
struct Lines {
    const Sensor& s;
    std::vector<float> ring;
    explicit Lines(const Sensor& sensor):s(sensor),ring(std::size_t(s.width)*3){}
    float level(unsigned x,unsigned y,unsigned c)const{
        unsigned ax=x-s.left,ay=y-s.top;
        double black=s.black[((ay%s.black_h)*s.black_w+ax%s.black_w)*s.channels+c];
        if(!s.delta_h.empty())black+=s.delta_h[ax];
        if(!s.delta_v.empty())black+=s.delta_v[ay];
        verify(black<s.white[c]);
        auto raw=s.samples[(std::size_t(y)*s.width+x)*s.channels+c];
        float v=float(std::clamp((raw-black)/(s.white[c]-black),0.,1.));
        if(!s.curves[c].empty())v=s.curves[c][unsigned(v*65535+.5f)];
        return v;
    }
    float* line(unsigned y){return ring.data()+(y%3)*s.width;}
    void load(unsigned y){
        auto p=line(y);
        for(unsigned x=s.left;x<s.right;++x)p[x]=level(x,y,0);
    }
    Pixel mosaic(unsigned x,unsigned y){
        // Reflect borders without changing CFA phase. Interpolate in linear light.
        auto a=line(y==s.top?y+1:y-1),b=line(y),d=line(y+1==s.bottom?y-1:y+1);
        unsigned l=x==s.left?x+1:x-1,r=x+1==s.right?x-1:x+1;
        unsigned phase=((y-s.top)%2)*2+(x-s.left)%2;
        unsigned c=s.pattern[phase];
        Pixel v{};v[c]=b[x];
        if(c==1){
            auto h=s.pattern[phase^1];
            v[h]=(b[l]+b[r])*.5f;v[2-h]=(a[x]+d[x])*.5f;
        }else{
            v[1]=(b[l]+b[r]+a[x]+d[x])*.25f;
            v[2-c]=(a[l]+a[r]+d[l]+d[r])*.25f;
        }
        return v;
    }
};
}
Image render(const Sensor& s){
    bool mono=!s.bayer&&s.channels==1;
    auto transform=mono?identity:display(s.camera);
    std::array<float,9> m{};
    for(unsigned i=0;i<9;++i)m[i]=static_cast<float>(transform[i]);
    float exposure=float(std::exp2(s.camera.exposure));
    Image out{s.w,s.h,{}};
    if(s.orientation>=5)std::swap(out.width,out.height);
    out.pixels.resize(std::size_t(s.w)*s.h*4);
    Lines lines(s);
    if(s.bayer){if(s.y>s.top)lines.load(s.y-1);lines.load(s.y);}
    for(unsigned j=0;j<s.h;++j){
        unsigned y=s.y+j;
        if(s.bayer&&y+1<s.bottom)lines.load(y+1);
        for(unsigned i=0;i<s.w;++i){
            unsigned x=s.x+i;
            Pixel v{};
            if(s.bayer)v=lines.mosaic(x,y);
            else if(mono)v.fill(lines.level(x,y,0)*exposure);
            else for(unsigned c=0;c<3;++c)v[c]=lines.level(x,y,c);
            auto o=s.orientation;
            unsigned u=(o==2||o==3||o==7||o==8)?s.w-1-i:i;
            unsigned t=(o==3||o==4||o==6||o==7)?s.h-1-j:j;
            if(o>=5)std::swap(u,t);
            auto p=out.pixels.data()+(std::size_t(t)*out.width+u)*4;
            for(unsigned k=0;k<3;++k)p[2-k]=srgb(m[k*3]*v[0]+m[k*3+1]*v[1]+m[k*3+2]*v[2]);
            p[3]=255;
        }
    }
    return out;
}
}
