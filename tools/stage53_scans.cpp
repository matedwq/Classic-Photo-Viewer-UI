// Offline fixture generator for the native display and thumbnail probes.
// Use the same horizontal T.6 run pairs in standalone JBIG2 and DjVu Smmr.
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
namespace {
using Bytes=std::vector<std::uint8_t>;
void be(Bytes& b,unsigned n,unsigned bytes=4){
    while(bytes)b.push_back(std::uint8_t(n>>(8*--bytes)));
}
void add(Bytes& b,const Bytes& payload){
    b.insert(b.end(),payload.begin(),payload.end());
}
Bytes runs(unsigned pairs,unsigned height,unsigned seed){
    constexpr std::string_view white[]={"000111","0111","1000","1011"};
    constexpr std::string_view black[]={"011","10","11","010"};
    Bytes data;
    unsigned index=0;
    auto append=[&](std::string_view bits){
        for(auto c:bits){
            if(!(index&7))data.push_back(0);
            if(c=='1')data.back()|=128>>(index&7);
            ++index;
        }
    };
    for(unsigned y=0;y<height;++y)
        for(unsigned x=0;x<pairs;++x){
            auto k=(x+3*y+seed+(x*y)%7)%4;
            append("001");append(white[k]);append(black[k]);
        }
    append("000000000001000000000001");
    return data;
}
Bytes scan(unsigned i,bool djvu){
    unsigned pairs=24+((i*29)%201),w=pairs*5,h=83+i;
    auto source=runs(pairs,h,i);
    if(djvu){
        Bytes data={'D','J','V','U','I','N','F','O'};
        be(data,10);be(data,w,2);be(data,h,2);
        add(data,{24,0,44,1,22,1,'S','m','m','r'});
        be(data,8+unsigned(source.size()));
        add(data,{'M','M','R',std::uint8_t(i&1)});
        be(data,w,2);be(data,h,2);add(data,source);
        Bytes b={'A','T','&','T','F','O','R','M'};
        be(b,unsigned(data.size()));add(b,data);
        return b;
    }
    Bytes b={0x97,'J','B','2',13,10,26,10,1};
    be(b,1);
    unsigned number=0;
    auto segment=[&](unsigned type,const Bytes& body){
        be(b,++number);be(b,type,1);be(b,0,1);be(b,type!=51,1);
        be(b,unsigned(body.size()));add(b,body);
    };
    Bytes page;be(page,w);be(page,h);page.resize(19);
    segment(48,page);
    page.resize(17);page.push_back(1);
    add(page,source);segment(38,page);segment(49,{});segment(51,{});
    return b;
}
}
int main(int argc,char** argv){
    if(argc!=3)return 2;
    unsigned i=std::stoul(argv[2]);
    if(i>=100)return 3;
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    auto b=scan(i,std::string_view(argv[1])=="djvu");
    return std::fwrite(b.data(),1,b.size(),stdout)==b.size()?0:4;
}
