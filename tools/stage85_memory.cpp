// Run separately with each build's native codec. Use the identical generated sensor.
#include "raw_correction_fixture.hpp"
#include <ctime>
#include <sys/resource.h>
int main(int argc,char** argv){
    if(argc!=3)return 1;
    const auto edge=unsigned(std::stoi(argv[1]));
    auto s=raw::unpack_dng(bayer(51022,{}));
    s.w=s.width=s.right=4096;
    s.h=s.height=s.bottom=3072;
    s.orientation=unsigned(std::stoi(argv[2]));
    s.samples.resize(size_t(s.w)*s.h);
    for(unsigned i=0;i<s.samples.size();i++)s.samples[i]=uint16_t((37*i+611*(i/s.w))%65101);
    auto& g=s.rgb_gain;
    g.right=s.w;g.bottom=s.h;
    g.width=2;g.height=2;
    g.scale_x=1./s.w;g.scale_y=1./s.h;
    g.gains={1.2f,1.f,.9f, .7f,1.1f,1.3f, .92f,1.05f,1.f, 1.f,.87f,1.f};
    ScopedDecodePolicy scalar({true,true});
    const auto start=std::clock();
    auto im=raw::render_dng_thumbnail(s,edge,edge*3/4);
    const double sec=double(std::clock()-start)/CLOCKS_PER_SEC;
    struct rusage mem{};
    if(getrusage(RUSAGE_SELF,&mem))return 2;
    std::cerr<<im.width<<" "<<im.height<<" "<<sec*1000<<" "<<mem.ru_maxrss<<'\n';
    std::cout.write(reinterpret_cast<const char*>(im.pixels.data()),im.pixels.size());
}
