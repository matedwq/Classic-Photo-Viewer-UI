#include "hevc_cu.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>
int main(){try{
    using namespace cpv;
    unsigned n=0;
    for(unsigned l=0;l<35;++l)for(unsigned u=0;u<35;++u){
        auto c=hevc_intra_candidates(l,u);auto s=c;std::sort(s.begin(),s.end());
        if(s[2]>34||s[0]==s[1]||s[1]==s[2])return 1;
        unsigned k=0;
        for(unsigned mode=0;mode<35;++mode){
            if(std::find(c.begin(),c.end(),mode)!=c.end())continue;
            if(hevc_intra_remaining(c,k++)!=mode)return 1;
            ++n;
        }
        if(k!=32)return 1;
    }
    if(hevc_intra_candidates(1,1)!=std::array<unsigned,3>{0,1,26}||
       hevc_intra_candidates(2,2)!=std::array<unsigned,3>{2,33,3}||
       hevc_intra_chroma(26,1)!=34||hevc_intra_chroma(26,4)!=26||n!=39200)return 1;
    std::cout<<"HEVC intra candidates/remainder "<<n<<" exact complement checks PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
