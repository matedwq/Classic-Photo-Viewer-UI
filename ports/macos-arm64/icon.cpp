#include "app_icon.hpp"
#include "icon_encode.hpp"
#include <fstream>
// Host-only tool. Build a native ICNS without a runtime image encoder.
int main(int argc,char** argv){
    if(argc!=2)return 2;
    using namespace cpv::icon_file;
    Bytes file{'i','c','n','s',0,0,0,0};
    auto put=[&](size_t p,unsigned n){
        for(int i=3;i>=0;--i){file[p+i]=n&255;n>>=8;}
    };
    for(auto [side,kind]:std::map<int,std::string>{{16,"icp4"},{32,"icp5"},{64,"icp6"},
        {128,"ic07"},{256,"ic08"},{512,"ic09"},{1024,"ic10"}}){
        auto frame=png(cpv::app_icon::render(side));
        file.insert(file.end(),kind.begin(),kind.end());
        file.resize(file.size()+4);
        put(file.size()-4,8+unsigned(frame.size()));
        file.insert(file.end(),frame.begin(),frame.end());
    }
    put(4,unsigned(file.size()));
    return std::ofstream(argv[1],std::ios::binary).write(reinterpret_cast<char*>(file.data()),file.size())?0:1;
}
