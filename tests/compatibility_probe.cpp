// Exercise the same first-image, partial JPEG, RAW preview and shell entry
// points used in production. Independent of any system image codec.
#include "apng_playback.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "jxl.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>

namespace {
using namespace cpv;
using Bytes=std::span<const std::uint8_t>;
struct MemoryStream final:ThumbnailInputStream {
    Bytes bytes;
    std::size_t pos{};
    bool length(std::uint64_t& n)override{n=bytes.size();return true;}
    bool seek(std::uint64_t offset)override{
        if(offset>bytes.size())return false;
        pos=std::size_t(offset);return true;
    }
    void rewind()override{pos=0;}
    ThumbnailReadResult read(std::span<std::uint8_t> out)override{
        const auto n=std::min(out.size(),bytes.size()-pos);
        std::copy_n(bytes.data()+pos,n,out.data());
        pos+=n;
        return {n,pos==bytes.size()};
    }
};
Image display(Bytes bytes,std::string_view& label){
    if(has_apng_control(bytes)){
        try{bool recovered=false;ApngPlayback player(decode_apng_for_display(bytes,recovered));if(recovered)label="partial ";return player.image();}
        catch(const std::runtime_error&){label="poster ";return decode_apng_default(bytes);}
    }
    if(bytes.size()>=2&&bytes[0]==255&&bytes[1]==216){
        auto result=decode_jpeg_for_display(bytes);
        if(result.partial)label="partial ";
        else if(result.reduction>1)label="preview ";
        return std::move(result.image);
    }
    if(has_png_signature(bytes)){
        auto png=decode_png_for_display(bytes);
        if(png.partial)label="partial ";
        return std::move(png.image);
    }
    if(has_jxl_signature(bytes)){
        JxlPlayback animation(bytes);
        return animation.image();
    }
    bool preview=false;
    bool base=false;
    bool incomplete=false;
    auto result=decode_for_viewer(bytes,preview,&base,&incomplete);
    if(incomplete)label="partial ";
    if(base)label="base ";
    if(preview)label="preview ";
    return result;
}
}
int main(int argc,char** argv)try{
    if(argc!=2&&argc!=3)return 2;
    auto edge=argc==3?std::stoul(argv[2]):256UL;
    if(edge<1||edge>1024)return 2;
    std::ifstream input(argv[1],std::ios::binary|std::ios::ate);
    if(!input||input.tellg()<=0||input.tellg()>256*1024*1024)return 3;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(input.tellg()));
    input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size()))return 4;
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    auto elapsed=[&]{return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();};
    try{
        std::string_view label;
        auto im=display(bytes,label);
        if(!im.width||!im.height||im.pixels.size()!=std::size_t(im.width)*im.height*4)return 5;
        std::cout<<label<<im.width<<"x"<<im.height;
    }catch(const std::runtime_error& e){std::cout<<"!"<<e.what();}
    std::cout<<'\t'<<elapsed()<<'\t'<<std::flush;
    start=Clock::now();
    try{
        MemoryStream stream;
        stream.bytes=bytes;
        auto thumb=decode_thumbnail_stream(stream,static_cast<unsigned>(edge));
        if(!thumb.bitmap.width||!thumb.bitmap.height||
           std::max(thumb.bitmap.width,thumb.bitmap.height)>edge)return 6;
        std::cout<<thumb.info.format<<":"<<thumb.info.path;
    }catch(const std::runtime_error& e){std::cout<<"!"<<e.what();}
    std::cout<<'\t'<<elapsed()<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 7;}
