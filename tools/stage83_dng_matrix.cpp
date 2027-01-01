// Supplementary test driver. Link with cpv_thumbnail_core and cpv_codec.
// The input photograph provides the variation in the test data. No image
// bytes are written to disk. Each RGB code value v becomes exactly v/256.
#include "deflate.hpp"
#include "dng.hpp"
#include "image_decode.hpp"
#include "raw.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace {
using Bytes=std::vector<std::uint8_t>;
constexpr unsigned width=1049,height=683,lines=97,strips=(height+lines-1)/lines;
void require(bool ok){if(!ok)throw std::runtime_error("LinearRaw layout mismatch");}

unsigned sample(unsigned value,unsigned depth){
    if(!value)return 0;
    auto k=std::bit_width(value)-1;
    unsigned bias=depth==16?15:depth==24?63:127;
    unsigned fraction=depth==16?10:depth==24?16:23;
    return ((bias+k-8)<<fraction)|((value-(1u<<k))<<(fraction-k));
}
Bytes make(const Bytes& rgb,unsigned depth,bool planar,bool big,unsigned step){
    const unsigned bytes=depth/8,channels=planar?1:3,planes=3/channels,count=planes*strips;
    constexpr unsigned fields=14,start=14+12*fields;
    const unsigned data=start+12+8*count;
    Bytes header,extra,pixels,lengths,offsets;
    auto write=[&](Bytes& b,unsigned v,unsigned size=4){
        for(unsigned j=0;j<size;++j)b.push_back(std::uint8_t(v>>(8*(big?size-1-j:j))));
    };
    auto tag=[&](unsigned id,unsigned v,unsigned type=4,unsigned n=1){
        write(header,id,2);write(header,type,2);write(header,n);
        write(header,(big&&type==3&&n==1)?v<<16:v);
    };
    for(unsigned c=0;c<3;++c)write(extra,depth,2);
    for(unsigned c=0;c<3;++c)write(extra,3,2);
    for(unsigned plane=0;plane<planes;++plane)for(unsigned y0=0;y0<height;y0+=lines){
        unsigned rows=std::min(lines,height-y0),stride=width*channels;
        Bytes buf(rows*stride*bytes);
        for(unsigned y=0;y<rows;++y){
            auto p=buf.data()+y*stride*bytes;
            for(unsigned i=0;i<stride;++i){
                auto u=sample(rgb[((y0+y)*width+i/channels)*3+plane+i%channels],depth);
                for(unsigned j=0;j<bytes;++j){
                    auto pos=step?j*stride+i:i*bytes+(big?j:bytes-1-j);
                    p[pos]=std::uint8_t(u>>((bytes-1-j)*8));
                }
            }
            if(step)for(unsigned j=stride*bytes;j-->step*channels;)p[j]-=p[j-step*channels];
        }
        if(step)buf=cpv::deflate::encode_zlib(buf);
        write(offsets,data+unsigned(pixels.size()));write(lengths,unsigned(buf.size()));
        pixels.insert(pixels.end(),buf.begin(),buf.end());
    }
    write(header,big?0x4d4d:0x4949,2);write(header,42,2);write(header,8);write(header,fields,2);
    tag(256,width);tag(257,height);tag(258,start,3,3);tag(259,step?8:1,3);tag(262,34892,3);
    tag(273,start+12,4,count);tag(274,1,3);tag(277,3,3);tag(278,lines);tag(279,start+12+4*count,4,count);
    tag(284,planar?2:1,3);tag(317,step==4?34895:step==2?34894:step==1?3:1,3);tag(339,start+6,3,3);
    tag(50706,big?0x01040000:0x401,1,4);write(header,0);
    for(auto p:{&extra,&offsets,&lengths})header.insert(header.end(),p->begin(),p->end());
    require(header.size()==data);
    header.insert(header.end(),pixels.begin(),pixels.end());
    return header;
}
}

int main(int argc,char** argv){
    try{
        const Bytes input(std::istreambuf_iterator<char>{std::cin},{});
        auto photo=cpv::decode_image(input);
        require(photo.width&&photo.height);
        Bytes rgb;
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
            auto p=photo.pixels.data()+4*(std::size_t(y)*photo.height/height*photo.width+std::size_t(x)*photo.width/width);
            for(auto k:{2,1,0})rgb.push_back(p[k]);
        }
        // The preceding release can run the inventory even if it cannot
        // open the reference. Keep display and thumbnail counts separate.
        if(argc==2&&std::string_view(argv[1])=="--inventory"){
            unsigned views=0,posters=0,total=0;
            for(unsigned depth:{16,24,32})for(bool split:{false,true})for(bool big:{false,true})for(unsigned step:{0,1,2,4}){
                auto file=make(rgb,depth,split,big,step);
                ++total;
                try{views+=cpv::decode_dng(file).width==width;}catch(const std::runtime_error&){}
                try{posters+=cpv::decode_thumbnail(file,256).bitmap.width==256;}catch(const std::runtime_error&){}
            }
            std::cout<<total<<" layouts, "<<views<<" full images, "<<posters<<" thumbnails\n";
            return 0;
        }
        auto reference=make(rgb,32,false,false,0);
        auto image=cpv::decode_dng(reference);
        auto thumb=cpv::decode_thumbnail(reference,256).bitmap;
        require(image.width==width&&image.height==height&&thumb.width==256);
        unsigned count=0;
        for(unsigned depth:{16,24,32})for(bool split:{false,true})for(bool big:{false,true})for(unsigned step:{0,1,2,4}){
            std::cout<<depth<<' '<<split<<' '<<big<<' '<<step<<std::flush;
            auto file=make(rgb,depth,split,big,step);
            auto sensor=cpv::raw::unpack_dng(file);
            require(sensor.floating.size()==rgb.size());
            for(std::size_t i=0;i<rgb.size();++i)require(sensor.floating[i]==rgb[i]/256.f);
            auto view=cpv::decode_dng(file);
            auto poster=cpv::decode_thumbnail(file,256).bitmap;
            require(image.width==view.width&&image.height==view.height&&view.pixels==image.pixels);
            require(thumb.width==poster.width&&thumb.height==poster.height&&poster.pixels==thumb.pixels);
            ++count;std::cout<<" OK\n";
        }
        std::cout<<count<<" layouts and "<<count*rgb.size()<<" samples matched\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
