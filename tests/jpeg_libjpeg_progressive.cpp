// Optional independent Linux system libjpeg test; never linked into cpv_codec/viewer.
#include <cstdio>
#include <cstdlib>
#include <jpeglib.h>
#include "jpeg.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
struct Case{unsigned w,h,sub,quality,restart;bool gray,noise;};
using Bytes=std::vector<std::uint8_t>;
Bytes encode(const Case& c,const Bytes& source,bool progressive){
    jpeg_compress_struct j{};jpeg_error_mgr err{};j.err=jpeg_std_error(&err);jpeg_create_compress(&j);
    unsigned char* memory=nullptr;unsigned long size=0;jpeg_mem_dest(&j,&memory,&size);
    j.image_width=c.w;j.image_height=c.h;j.input_components=c.gray?1:3;j.in_color_space=c.gray?JCS_GRAYSCALE:JCS_RGB;
    jpeg_set_defaults(&j);jpeg_set_quality(&j,static_cast<int>(c.quality),TRUE);
    if(!c.gray){
        j.comp_info[0].h_samp_factor=c.sub?2:1;j.comp_info[0].v_samp_factor=c.sub==2?2:1;
        j.comp_info[1].h_samp_factor=j.comp_info[1].v_samp_factor=j.comp_info[2].h_samp_factor=j.comp_info[2].v_samp_factor=1;
    }
    j.optimize_coding=TRUE;j.restart_interval=c.restart;if(progressive)jpeg_simple_progression(&j);
    jpeg_start_compress(&j,TRUE);
    while(j.next_scanline<j.image_height){JSAMPROW row=const_cast<JSAMPROW>(source.data()+std::size_t(j.next_scanline)*c.w*j.input_components);jpeg_write_scanlines(&j,&row,1);}
    jpeg_finish_compress(&j);Bytes out(memory,memory+size);std::free(memory);jpeg_destroy_compress(&j);return out;
}
Bytes reference(const Bytes& in,unsigned w,unsigned h){
    jpeg_decompress_struct j{};jpeg_error_mgr err{};j.err=jpeg_std_error(&err);jpeg_create_decompress(&j);
    jpeg_mem_src(&j,in.data(),static_cast<unsigned long>(in.size()));jpeg_read_header(&j,TRUE);
    j.out_color_space=JCS_RGB;j.do_fancy_upsampling=TRUE;jpeg_start_decompress(&j);
    if(j.output_width!=w||j.output_height!=h||j.output_components!=3)throw std::runtime_error("libjpeg dimensions");
    Bytes out(std::size_t(w)*h*3);
    while(j.output_scanline<j.output_height){JSAMPROW row=out.data()+std::size_t(j.output_scanline)*w*3;jpeg_read_scanlines(&j,&row,1);}
    jpeg_finish_decompress(&j);jpeg_destroy_decompress(&j);return out;
}
int main(){try{
    const Case cases[]={{257,193,0,85,0,true,true},{513,257,0,95,0,false,true},{321,241,1,70,7,false,true},{641,479,2,85,11,false,true},{1025,769,2,90,17,false,false},{129,257,1,35,1,false,false}};
    unsigned passed=0;std::uint32_t rng=20261209;
    for(auto c:cases){
        unsigned channels=c.gray?1:3;Bytes pixels(std::size_t(c.w)*c.h*channels);
        for(unsigned y=0;y<c.h;++y)for(unsigned x=0;x<c.w;++x)for(unsigned k=0;k<channels;++k){
            rng=rng*1664525u+1013904223u;
            pixels[(std::size_t(y)*c.w+x)*channels+k]=static_cast<std::uint8_t>(c.noise?rng>>24:(x/4+y/8+37*k)%256);
        }
        auto seq=encode(c,pixels,false),prog=encode(c,pixels,true);
        auto a=cpv::decode_jpeg(seq),b=cpv::decode_jpeg(prog);
        auto x=reference(seq,c.w,c.h),y=reference(prog,c.w,c.h);
        if(a.width!=c.w||a.height!=c.h||b.width!=c.w||b.height!=c.h||a.pixels!=b.pixels||x!=y)throw std::runtime_error("cross-mode pixel parity");
        unsigned maximum=0;std::uint64_t sum=0;
        for(std::size_t i=0;i<std::size_t(c.w)*c.h;++i){
            if(b.pixels[i*4+3]!=255)throw std::runtime_error("alpha");
            for(unsigned k=0;k<3;++k){auto e=static_cast<unsigned>(std::abs(int(b.pixels[i*4+2-k])-int(y[i*3+k])));maximum=std::max(maximum,e);sum+=e;}
        }
        double mean=double(sum)/(std::uint64_t(c.w)*c.h*3);
        // General centered interpolation and libjpeg fancy rounding differ;
        // preserve the existing Pillow thresholds for 444 and 422/420.
        unsigned limit=c.sub?6:3;double meanLimit=c.sub?1.4:0.8;
        bool ok=maximum<=limit&&mean<=meanLimit;
        std::cout<<"libjpeg progressive "<<c.w<<"x"<<c.h<<" sub="<<c.sub<<" restart="<<c.restart<<" max="<<maximum<<" mean="<<mean<<" "<<(ok?"PASS":"FAIL")<<std::endl;
        passed+=ok;
    }
    std::cout<<"Independent system libjpeg progressive: "<<passed<<"/6 PASS\n";return passed==6?0:2;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
