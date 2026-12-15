// Bounded standalone entry for ASan/UBSan corpus replay. Expected malformed or
// deferred input has an explicit exit category. Unexpected exceptions fail.
#include "avif_raster.hpp"
#include "checksums.hpp"
#include <fstream>
#include <iostream>
#include <string_view>
int main(int argc,char** argv){try{
    if(argc!=3||(std::string_view(argv[1])!="direct"&&std::string_view(argv[1])!="graph"))
        throw std::logic_error("usage: avif_sanitize_probe direct|graph INPUT");
    std::ifstream input(argv[2],std::ios::binary|std::ios::ate);
    if(!input)throw std::logic_error("sanitizer input open");
    const auto size=input.tellg();
    if(size<0||size>std::streamoff(256u*1024u*1024u))throw std::logic_error("sanitizer input budget");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        throw std::logic_error("sanitizer input read");
    const auto image=std::string_view(argv[1])=="direct"?cpv::decode_avif_direct_primary(bytes):
        cpv::decode_avif_image_primary(bytes);
    if(!image.width||!image.height||image.pixels.size()!=std::size_t(image.width)*image.height*4)
        throw std::logic_error("sanitizer output geometry");
    cpv::ChecksumStream hash;hash.update(image.pixels);
    std::cout<<"{\"width\":"<<image.width<<",\"height\":"<<image.height<<",\"bytes\":"
        <<image.pixels.size()<<",\"bgra_sha256\":\""<<hash.digest().sha256<<"\"}\n";
    return 0;
}catch(const cpv::AvifUnsupported& error){std::cerr<<"UNSUPPORTED: "<<error.what()<<'\n';return 3;}
catch(const std::runtime_error& error){std::cerr<<"INVALID: "<<error.what()<<'\n';return 2;}
catch(const std::exception& error){std::cerr<<"UNEXPECTED: "<<error.what()<<'\n';return 1;}}
