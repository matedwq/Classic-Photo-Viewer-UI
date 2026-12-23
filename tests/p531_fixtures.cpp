// Standalone fixture generator. No image libraries or system encoders.
#include "png.hpp"
#include "deflate.hpp"
#include <fstream>
#include <string>
using cpv::pack::Bytes;
void write(const char* name,const Bytes& b){
    std::ofstream f(name,std::ios::binary);f.exceptions(std::ios::failbit|std::ios::badbit);
    f.write(reinterpret_cast<const char*>(b.data()),b.size());
}
int main(){
    constexpr unsigned w=4000,h=3000;
    Bytes b(54+w*h*3);
    auto le=[&](unsigned i,unsigned v){for(unsigned k=0;k<4;++k)b[i+k]=v>>(8*k);};
    b[0]='B';b[1]='M';le(2,unsigned(b.size()));le(10,54);le(14,40);le(18,w);le(22,h);le(26,1+24*65536);
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
        auto p=b.data()+54+3*(y*w+x);
        p[0]=x+y;p[1]=(x^y)>>2;p[2]=x/3+y/5;
    }
    write("gradient.bmp",b);
    b={137,80,78,71,13,10,26,10};
    auto be=[&](unsigned v){for(int i=24;i>=0;i-=8)b.push_back(v>>i);};
    auto chunk=[&](const char* id,const Bytes& data){
        be(unsigned(data.size()));auto start=b.size();
        b.insert(b.end(),id,id+4);b.insert(b.end(),data.begin(),data.end());
        be(cpv::image_crc32(cpv::pack::View(b).subspan(start)));
    };
    chunk("IHDR",{0,0,w>>8,w&255,0,0,h>>8,h&255,8,6,0,0,0});
    Bytes data((1+4*w)*h);
    for(unsigned y=0;y<h;++y){
        auto p=data.data()+y*(w*4+1);
        *p++=1;
        for(unsigned x=0;x<w;++x){
            *p++=x?1:y;*p++=x?0:y/2;*p++=x?3:0;*p++=x?0:y;
        }
    }
    chunk("IDAT",cpv::deflate::encode_zlib(data,4,cpv::deflate::BlockMode::dynamic));
    chunk("IEND",{});
    write("gradient.png",b);
}
