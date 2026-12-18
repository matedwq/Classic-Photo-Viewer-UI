#include "cr2.hpp"
#include "image_decode.hpp"
#include "image_properties.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using Bytes=std::vector<std::uint8_t>;
void require(bool valid,const char* message){if(!valid)throw std::runtime_error(message);}
void put(Bytes& b,unsigned off,unsigned v,unsigned n=4){
    for(unsigned i=0;i<n;++i)b.at(off+i)=static_cast<std::uint8_t>(v>>(8*i));
}
Bytes fixture(){
    // Synthetic EOS 350D geometry. One zero difference bit per sample.
    Bytes b(2048);
    auto directory=[&](unsigned off,unsigned n){put(b,off,n,2);};
    auto field=[&](unsigned off,unsigned i,unsigned tag,unsigned type,unsigned n,unsigned value){
        unsigned at=off+2+12*i;
        put(b,at,tag,2);put(b,at+2,type,2);put(b,at+4,n);put(b,at+8,value);
    };
    put(b,0,0x002a4949);put(b,4,16);put(b,8,0x00025243);put(b,12,160);
    directory(16,4);field(16,0,271,2,6,80);field(16,1,272,2,23,90);
    field(16,2,274,3,1,6);field(16,3,34665,4,1,120);
    std::string make="Canon",model="Canon EOS 350D DIGITAL";
    std::copy(make.begin(),make.end(),b.begin()+80);std::copy(model.begin(),model.end(),b.begin()+90);
    directory(120,1);field(120,0,37500,7,1'500,300);
    directory(300,3);field(300,0,16,4,1,0x80000189);field(300,1,224,3,17,350);
    field(300,2,0x4001,3,582,400);
    unsigned k=350;
    for(auto value:{34,3516,2328,1,1,52,19,3507,2322}){put(b,k,value,2);k+=2;}
    put(b,400,1164,2);
    for(unsigned p=450;p<458;p+=2)put(b,p,1024,2);
    directory(160,4);
    field(160,0,259,3,1,6);field(160,1,273,4,1,2048);
    field(160,3,50752,3,3,240);put(b,240,1,2);put(b,242,1758,2);put(b,244,1758,2);
    b.insert(b.end(),{255,216,255,196,0,20,0,1});
    b.insert(b.end(),16,0);
    b.insert(b.end(),{255,195,0,14,12,9,24,6,222,2,1,17,0,2,17,0,
                      255,218,0,10,2,1,0,2,0,1,0,0});
    b.insert(b.end(),3516*2328/8,0);
    b.insert(b.end(),{255,217});
    field(160,2,279,4,1,static_cast<unsigned>(b.size()-2048));
    return b;
}
void reject(const Bytes& b){
    try{(void)cpv::decode_cr2(b);}catch(const std::runtime_error&){return;}
    throw std::runtime_error("Invalid CR2 accepted");
}
void synthetic(){
    auto b=fixture();
    auto d=cpv::cr2_info(b);
    require(d.width==3516&&d.height==2328&&d.orientation==6&&d.preview.empty(),"sensor geometry");
    auto s=cpv::raw::unpack_cr2(b);
    require(s.samples.size()==3516*2328&&std::all_of(s.samples.begin(),s.samples.end(),
        [](auto x){return x==2048;}),"synthetic SOF3");
    require(s.pattern==std::array<unsigned,4>{1,2,0,1},"odd-row Bayer crop");
    auto img=cpv::decode_image(b);
    require(img.width==2304&&img.height==3456&&img.pixels[3]==255,"signature dispatch and orientation");
    auto t=cpv::decode_thumbnail(b,96);
    require(t.info.path=="cr2-native"&&t.bitmap.width==64&&t.bitmap.height==96,"sensor thumbnail");
    cpv::ThumbnailLimits limits;limits.source_pixels=1024;
    bool denied=false;
    try{(void)cpv::decode_thumbnail(b,96,limits);}catch(const cpv::ThumbnailError&){denied=true;}
    require(denied,"sensor budget not enforced");
    for(auto size:{0u,15u,16u,50u,119u,300u,2048u,static_cast<unsigned>(b.size()-1)})
        reject(Bytes(b.begin(),b.begin()+size));
    auto bad=[&](unsigned at,unsigned value,unsigned n=4){auto m=b;put(m,at,value,n);reject(m);};
    bad(10,3,1);bad(12,0xfffffffe);bad(16,4097,2);bad(16+2+12,271,2);
    bad(50,9,2);bad(130,0xfffffffe);bad(310,0);bad(322,1900);bad(352,6000,2);
    bad(360,3507,2);bad(400,1,2);bad(450,0,2);bad(240,33,2);bad(242,1757,2);
    bad(244,0,2);bad(182,0xffffffff);bad(194,0xffffffff);bad(2076,14,1);
    std::cout<<"CR2 synthetic sensor, orientation, preview fallback and invalid input PASS\n";
}
void real(const std::filesystem::path& input,const std::filesystem::path& output){
    std::ifstream f(input,std::ios::binary);
    Bytes b{std::istreambuf_iterator<char>(f),{}};
    auto d=cpv::cr2_info(b);
    auto write=[&](const char* name,const auto& v){
        std::ofstream stream(output/name,std::ios::binary);
        stream.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(v.front()));
        stream.close();require(bool(stream),"output");
    };
    {auto s=cpv::raw::unpack_cr2(b);write("sensor.u16",s.samples);}
    auto img=cpv::decode_image(b);
    require(img.width==d.crop_width&&img.height==d.crop_height&&d.orientation==1,"real dimensions");
    write("display.bgra",img.pixels);
    auto props=cpv::inspect_image_properties(b,{},img.width,img.height).copy_all();
    require(props.find("CR2")!=std::string::npos&&props.find("Canon EOS")!=std::string::npos,"camera properties");
    if(b.size()>cpv::ThumbnailLimits{}.input_bytes){
        struct Stream final:cpv::ThumbnailInputStream {
            std::span<const std::uint8_t> data;
            std::size_t pos{};
            bool length(std::uint64_t& n)override{n=data.size();return true;}
            void rewind()override{pos=0;}
            cpv::ThumbnailReadResult read(std::span<std::uint8_t> out)override{
                auto n=std::min({out.size(),data.size()-pos,std::size_t(997)});
                std::copy_n(data.data()+pos,n,out.data());pos+=n;return {n,pos==data.size()};
            }
        } stream;
        stream.data=b;
        auto prefix=cpv::read_thumbnail_input(stream);
        require(stream.pos==cpv::cr2_preview_end(b)&&prefix.size()==stream.pos,"bounded CR2 input");
        b=std::move(prefix);
    }
    for(unsigned edge:{96u,256u,512u}){
        auto t=cpv::decode_thumbnail(b,edge);
        require(t.info.path=="cr2-jpeg-preview"&&t.bitmap.width==edge&&!t.bitmap.has_alpha,"embedded thumbnail");
    }
    std::cout<<input.filename()<<" "<<d.width<<" x "<<d.height<<" -> "<<img.width<<" x "<<img.height
             <<" + Properties and embedded JPEG thumbnails PASS\n";
}
}
int main(int argc,char** argv){
    try{
        if(argc==1)synthetic();
        else if(argc==3)real(argv[1],argv[2]);
        else throw std::runtime_error("Usage: cr2_tests [input.CR2 output-directory]");
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
