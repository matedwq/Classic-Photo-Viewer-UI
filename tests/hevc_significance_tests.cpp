#include "hevc_significance.hpp"
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    unsigned n=0;
    for(unsigned l=2;l<=5;++l)for(unsigned c=0;c<(l==5?1u:3u);++c)
      for(unsigned s=0;s<(l<=3?3u:1u);++s)
      for(unsigned gy=0;gy<(1u<<(l-2));++gy)for(unsigned gx=0;gx<(1u<<(l-2));++gx)
      for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x)for(unsigned k=0;k<4;++k){
        if(hevc_significance_context(l,c,static_cast<HevcScan>(s),gx,gy,x,y,k&1,k&2)>=42)return 1;
        ++n;
      }
    if(hevc_significance_context(2,0,HevcScan::diagonal,0,0,3,3,false,false)!=8||
       hevc_significance_context(3,1,HevcScan::horizontal,1,0,0,0,false,false)!=38||
       hevc_significance_context(5,0,HevcScan::diagonal,0,0,0,0,true,true)!=0)return 1;
    std::array<std::uint8_t,2> z{254,128};HevcCabac a(z);auto c=init_hevc_significance_contexts(22);
    HevcLastCoeff last;last.log2_size=2;bool called=false;
    if(!read_hevc_significance(a,c,last,[&](const HevcSignificantGroup& g,HevcCabac&){
        called=true;return g.present&&!g.flag_coded&&g.ranks==std::vector<unsigned>{0};
    })||!called||a.bits_read()!=9||!a.terminate())return 1;
    std::cout<<"HEVC significance context "<<n<<" bounded checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
