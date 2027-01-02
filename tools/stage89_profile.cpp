// Standalone reference checks. Build against cpv_codec with src and tests on the include path.
#include "heif_icc.hpp"
#include "professional.hpp"
#include "stage40_patterns.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <iostream>

namespace {
using namespace cpv;
using namespace patterns;
using Triple=std::array<double,3>;
using Matrix=std::array<Triple,3>;

double det(const Matrix& m){
    const auto& [a,b,c]=m;
    return a[0]*(b[1]*c[2]-b[2]*c[1])+a[1]*(b[2]*c[0]-b[0]*c[2])+a[2]*(b[0]*c[1]-b[1]*c[0]);
}

void colour(unsigned index){
    // Solve against the forward linear sRGB to D50 XYZ matrix. Read the
    // quantised input colourants directly from the test profile's XYZ tags.
    constexpr Matrix srgb{{
        {.4360747,.2225045,.0139322},
        {.3850649,.7168786,.0971045},
        {.1430804,.0606169,.7141733}
    }};
    auto profile=matrix(index);
    Matrix basis{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        unsigned v=0;
        for(unsigned k=0;k<4;++k)v=256*v+profile.at(212+20*i+4*j+k);
        basis[i][j]=std::bit_cast<std::int32_t>(v)/65536.;
    }
    constexpr unsigned n=33;
    Image input{n*n,n,{}};
    for(unsigned i=0;i<n*n*n;++i){
        for(unsigned k:{1u,n,n*n})input.pixels.push_back(std::uint8_t(((i/k%n)*255+16)/32));
        input.pixels.push_back(std::uint8_t(i));
    }
    HeifColor spec{};
    spec.profile={0,profile.size()};
    auto image=input;
    heif_icc_to_srgb(image,profile,&spec,4);
    int maximum=0,total=0;
    for(unsigned i=0;i<n*n*n;++i){
        Triple xyz{};
        for(unsigned j=0;j<3;++j)for(unsigned k=0;k<3;++k)
            xyz[k]+=basis[j][k]*input.pixels[4*i+2-j]/255.;
        check(input.pixels[4*i+3]==image.pixels[4*i+3],"ICC alpha");
        for(unsigned j=0;j<3;++j){
            auto modified=srgb;
            modified[j]=xyz;
            double x=std::clamp(det(modified)/det(srgb),0.,1.);
            int expected=int(std::round(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055)));
            int delta=std::abs(image.pixels[4*i+2-j]-expected);
            maximum=std::max(maximum,delta);
            total+=delta;
        }
    }
    std::printf("ICC,%u,%u,code,%d,%d\n",index,n*n*n,maximum,total);
    check(maximum<=1,"ICC code");
}

Bytes xt(unsigned mode,int level){
    auto data=xtOpacity(mode);
    auto length=jpeg().size();
    check(data.size()>length,"XT test vector");
    data.resize(data.size()-length+2);
    Bytes q(65,8);
    q[0]=0;
    marker(data,219,q);
    marker(data,192,{8,0,8,0,8,1,1,17,0});
    // A single DC coefficient with quantiser 8, followed by EOB.
    Bytes h(36);
    int diff=level-128;
    unsigned count=std::bit_width(unsigned(std::abs(diff)));
    h[1]=h[19]=1;h[17]=std::uint8_t(count);h[18]=16;
    marker(data,196,h);marker(data,218,{1,1,0,0,63,0});
    unsigned mag=unsigned(diff<0?diff+(1<<count)-1:diff);
    unsigned padding=(8-(count+2)%8)%8;
    unsigned value=(mag<<(padding+1))+((1u<<padding)-1);
    if(count+2>8)data.push_back(std::uint8_t(value>>8));
    data.push_back(std::uint8_t(value));
    put(data,0xffd9,2);
    return data;
}

void opacity(unsigned mode){
    double maximum=0,total=0;
    for(int level=0;level<256;++level){
        std::vector<float> samples;
        auto im=decode_hdr(xt(mode,level),{0,1,false,&samples});
        check(samples.size()==256&&im.pixels.size()==256,"XT geometry");
        constexpr double alpha=128./255;
        double expected=std::min(1.,(level+1)*256./65535)/(mode==2?alpha:1.);
        for(unsigned i=0;i<256;++i){
            if(i%4==3)check(im.pixels[i]==128,"XT alpha code");
            double delta=std::abs(samples[i]-(i%4==3?alpha:expected));
            check(std::isfinite(delta),"XT value");
            maximum=std::max(maximum,delta);
            total+=delta;
        }
    }
    std::printf("JPEG XT,%u,%u,linear,%.10g,%.10g\n",mode,256*64,maximum,total);
    check(maximum<3.e-7,"XT linear error");
}
}
int main()try{
    std::puts("format,case,pixels,unit,largest_error,total_absolute_error");
    for(unsigned i=0;i<4;++i)colour(i);
    for(unsigned mode:{1,2})opacity(mode);
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
