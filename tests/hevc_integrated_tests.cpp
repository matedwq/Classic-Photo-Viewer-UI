#include "hevc_integrated.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;unsigned n=0;
    for(unsigned c=3;c<=6;++c)for(unsigned d=0;d<=c-3;++d){
        unsigned side=1u<<c,q=side>>d;
        for(unsigned y=0;y<side;y+=8)for(unsigned x=0;x<side;x+=8){
            auto o=hevc_qg_origin(x,y,c,d,3);
            if(o!=std::array<unsigned,2>{x/q*q,y/q*q})return 1;
            ++n;
        }
    }
    try{(void)hevc_qg_origin(0,0,3,1,3);return 1;}catch(const std::runtime_error&){}
    try{(void)hevc_qg_origin(64,0,6,0,3);return 1;}catch(const std::runtime_error&){}
    std::cout<<"HEVC QG origin "<<n<<" exact checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
