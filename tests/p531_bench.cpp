// Linux Release harness. Compile this source against each tag's static cores.
// One input and operation per process. Timings exclude hashing and initial I/O.
#include "thumbnail_decode.hpp"
#include "image_decode.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include "viewport.hpp"
#include "layers.hpp"
#include <string>
#include <chrono>
#include <fstream>
#include <iostream>
#include <cstring>
using namespace cpv;
using View=std::span<const std::uint8_t>;
struct Source final:ThumbnailInputStream {
    View bytes;
    std::size_t pos{},total{};
    bool length(std::uint64_t& n)override{n=bytes.size();return true;}
    bool seek(std::uint64_t x)override{if(x>bytes.size())return false;pos=x;return true;}
    void rewind()override{pos=0;}
    ThumbnailReadResult read(std::span<std::uint8_t> dst)override{
        auto n=std::min(dst.size(),bytes.size()-pos);
        if(n)std::memcpy(dst.data(),bytes.data()+pos,n);
        pos+=n;total+=n;
        return {n,pos==bytes.size()};
    }
};
int main(int argc,char** argv)try{
    if(argc!=4)return 2;
    std::ifstream file(argv[1],std::ios::binary|std::ios::ate);
    if(!file||file.tellg()<=0||file.tellg()>128*1024*1024)return 3;
    std::vector<std::uint8_t> input(static_cast<std::size_t>(file.tellg()));
    file.seekg(0);if(!file.read(reinterpret_cast<char*>(input.data()),input.size()))return 4;
    using Clock=std::chrono::steady_clock;
    std::string action=argv[2];
    Image scan;
    if(action=="zoom")scan=decode_bmp(input);
    for(int repeat=std::stoi(argv[3]);repeat>0;--repeat){
        Image im;
        bool alpha=false;
        std::size_t read=input.size();
        auto t=Clock::now();
        if(action=="256"){
            Source stream;stream.bytes=input;
            auto bmp=decode_thumbnail_stream(stream,256).bitmap;
            alpha=bmp.has_alpha;
            im={bmp.width,bmp.height,std::move(bmp.pixels)};
            read=stream.total;
        }else if(action=="zoom"){
            im=viewport::raster_region(scan,{13001,9751,5324,3651,512,512},{});
            read=0;
        }else{
            bool preview=false;
            if(input.size()>2&&input[0]==255&&input[1]==216)im=decode_jpeg_for_display(input).image;
            else if(has_png_signature(input))im=decode_png_for_display(input).image;
            else if(scene_signature(input))im=parse_scene(input).draw(0,0);
            else im=decode_for_viewer(input,preview);
            alpha=has_transparency(im);
        }
        auto us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-t).count();
        // Linux ru_maxrss can include the launcher before exec. Read
        // this executable's resident high water mark instead.
        std::ifstream status("/proc/self/status");
        std::string field;
        std::size_t peak=0;
        while(status>>field){
            if(field=="VmHWM:"){status>>peak;break;}
            std::getline(status,field);
        }
        if(!peak)return 5;
        std::uint64_t hash=14695981039346656037ull;
        for(auto v:im.pixels)hash=(hash^v)*1099511628211ull;
        std::cout<<us<<" "<<peak<<" "<<read<<" "<<im.width<<" "<<im.height<<" "<<alpha<<" "<<hash<<"\n";
    }
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
