// Read-only replay of a local microscopy file, including oversized stacks.
// Output is a page count and geometry + BGRA checksum + microseconds for
// the first, middle and final planes, then five independent shell requests.
#include "scientific.hpp"
#include "thumbnail_decode.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace cpv;
class File final : public ThumbnailInputStream {
    std::ifstream file;
    std::uint64_t size{};
public:
    explicit File(const char* path):file(path,std::ios::binary|std::ios::ate){
        if(!file || file.tellg()<=0)throw std::runtime_error("input");
        size=std::uint64_t(file.tellg());
    }
    bool length(std::uint64_t& n) override {n=size;return true;}
    bool seek(std::uint64_t pos) override {
        file.clear();
        return pos<=size&&bool(file.seekg(std::streamoff(pos)));
    }
    void rewind() override {if(!seek(0))throw std::runtime_error("rewind");}
    ThumbnailReadResult read(std::span<std::uint8_t> dest) override {
        file.read(reinterpret_cast<char*>(dest.data()),std::streamsize(dest.size()));
        if(file.bad())throw std::runtime_error("read");
        return {std::size_t(file.gcount()),file.eof()||file.tellg()==std::streamoff(size)};
    }
    TiffInput input(){
        return {size,this,[](void* p,std::uint64_t offset,std::span<std::uint8_t> dst){
            auto& f=*static_cast<File*>(p);
            if(!f.seek(offset)||f.read(dst).bytes!=dst.size())throw std::runtime_error("plane");
        }};
    }
};
template<class Fn> bool measure(Fn fn){
    try{
        auto start=std::chrono::steady_clock::now();
        auto image=fn();
        auto time=std::chrono::steady_clock::now()-start;
        if(!image.width||!image.height||image.pixels.size()!=4ull*image.width*image.height)
            throw std::runtime_error("pixels");
        std::uint64_t hash=0;
        for(auto v:image.pixels)hash=hash*131+v;
        std::cout<<' '<<image.width<<'x'<<image.height<<' '<<hash<<' '
                 <<std::chrono::duration_cast<std::chrono::microseconds>(time).count();
        return true;
    }catch(const std::exception&){std::cout<<" - - -";return false;}
}
}
int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    auto file=std::make_shared<File>(argv[1]);
    auto book=cpv::ScenePlayback::microscopy(file->input(),file);
    if(!book||!book->pages())return 2;
    std::cout<<book->pages();
    bool ok=true;
    for(auto page:{0u,book->pages()/2,book->pages()-1})
        ok&=measure([&]{return book->pages()==1?book->image():book->page(page);});
    for(unsigned edge:{96u,128u,256u,512u,1024u})
        ok&=measure([&]{file->rewind();return cpv::decode_thumbnail_stream(*file,edge).bitmap;});
    std::cout<<'\n';
    return ok?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
