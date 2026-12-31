// Cross-check large single-strip TIFF crops against the ordinary dense LZW
// decoder, one dictionary reset interval at a time. Testing only.
#include "tiff.hpp"
#include "tiff_lzw.hpp"
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <cstdio>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using Bytes=std::vector<std::uint8_t>;
static void check(bool ok){if(!ok)throw std::runtime_error("sparse TIFF comparison failed");}
int main(int argc,char** argv){
    using namespace cpv;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
#endif
    check(argc==5);
    const unsigned offset=std::stoul(argv[1]),size=std::stoul(argv[2]);
    const unsigned bytes=std::stoul(argv[3]),spp=std::stoul(argv[4]);
    Bytes data(std::istreambuf_iterator<char>(std::cin),{});
    check((spp==1||spp==3||spp==4)&&(bytes==1||bytes==2)&&
          offset<data.size()&&size<=data.size()-offset&&data[0]=='I');
    TiffInput source(data);
    auto f=tiff_pages(source,true).front().full;
    auto input=std::span(data).subspan(offset,size);
    std::array<unsigned,4096> lengths{};
    std::fill_n(lengths.begin(),256,1u);
    unsigned pos=0,used=0,next=258,bits=9,prev=0,count=0,spare=0;
    std::uint64_t total=0;
    Bytes segment;
    auto emit=[&](unsigned code){
        spare=(spare<<bits)|code;
        count+=bits;
        while(count>=8){count-=8;segment.push_back(std::uint8_t(spare>>count));}
    };
    const auto expected=std::uint64_t(f.width)*f.height*bytes*spp;
    auto sparse=sparse_tiff_lzw(input,expected);
    std::size_t index=0;
    for(;;){
        check(pos+bits<=size*8);
        unsigned c=0;
        for(unsigned i=0;i<bits;++i,++pos)c=c*2+((input[pos/8]>>(7-pos%8))&1);
        if(c==256||c==257){
            if(used){
                emit(257);if(count)segment.push_back(std::uint8_t(spare<<(8-count)));
                auto dense=decode_tiff_lzw(segment,used);
                for(unsigned i=0;i<used;++i)if(dense[i]){
                    check(index<sparse.size()&&sparse[index].offset==total+i&&sparse[index].value==dense[i]);
                    ++index;
                }
                total+=used;
            }
            if(c==257)break;
            segment.clear();bits=9;prev=used=count=spare=0;next=258;emit(256);
            continue;
        }
        check(c<=next&&c<4096);
        emit(c);
        const auto n=c==next?prev+1:lengths[c];
        if(prev&&next<4096)lengths[next++]=prev+1;
        if(next==(1u<<bits)-1&&bits<12)++bits;
        prev=n;used+=n;
    }
    check(total==expected&&index==sparse.size());
    // Each fixture is single-strip, little-endian and either grey, RGB,
    // or associated RGBA. Compare three independent native-resolution crops.
    check(f.width>=64&&f.height>=64);
    const unsigned max=(1u<<(8*bytes))-1;
    for(unsigned p:{0u,1u,2u}){
        unsigned x0=(f.width-64)*p/2,y0=(f.height-64)*p/2;
        auto crop=decode_tiff_region(source,f.offset,{x0,y0,64,64});
        check(crop.width==64&&crop.height==64);
        for(unsigned y=0;y<64;++y){
            unsigned start=((y0+y)*f.width+x0)*bytes*spp;
            std::array<std::uint8_t,512> row{};
            for(auto b:sparse)if(b.offset>=start&&b.offset-start<64*spp*bytes)row[b.offset-start]=b.value;
            for(unsigned x=0;x<64;++x){
                auto channel=[&](unsigned c){
                    unsigned k=(spp*x+c)*bytes;
                    return unsigned(row[k])+(bytes==2?256*row[k+1]:0);
                };
                unsigned a=spp==4?channel(3):max;
                for(unsigned c=0;c<4;++c){
                    auto v=c==3?a:channel(spp==1?0:2-c);
                    if(c<3&&spp==4)v=a?unsigned((std::uint64_t(v)*max+a/2)/a):0u;
                    check(crop.pixels[(64*y+x)*4+c]==(v*255+max/2)/max);
                }
            }
        }
    }
    std::cout<<total<<" "<<index<<" "<<3*64*64<<"\n";
}
