#include "thumbnail_decode.hpp"
#include <chrono>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("usage: thumbnail_decode_probe INPUT EDGE OUTPUT_BGRA");
    unsigned edge=0;const std::string_view argument(argv[2]);
    const auto parsed=std::from_chars(argument.data(),argument.data()+argument.size(),edge);
    if(parsed.ec!=std::errc{}||parsed.ptr!=argument.data()+argument.size()||!edge||edge>1024)
        throw std::runtime_error("edge must be 1..1024");
    std::ifstream input(argv[1],std::ios::binary|std::ios::ate);
    const auto size=input.tellg();
    if(!input||size<=0||size>64LL*1024*1024)throw std::runtime_error("input file size");
    input.seekg(0);std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    if(!input)throw std::runtime_error("input read");
    const auto start=std::chrono::steady_clock::now();
    const auto result=cpv::decode_thumbnail(bytes,edge);
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::ofstream output(argv[3],std::ios::binary|std::ios::trunc);
    output.write(reinterpret_cast<const char*>(result.bitmap.pixels.data()),static_cast<std::streamsize>(result.bitmap.pixels.size()));
    if(!output)throw std::runtime_error("output write");
    std::cout<<"{\"status\":\"PASS\",\"format\":\""<<result.info.format<<"\",\"path\":\""<<result.info.path
        <<"\",\"source_width\":"<<result.info.source_width<<",\"source_height\":"<<result.info.source_height
        <<",\"decoded_width\":"<<result.info.decoded_width<<",\"decoded_height\":"<<result.info.decoded_height
        <<",\"orientation\":"<<result.info.orientation<<",\"jpeg_denominator\":"<<result.info.jpeg_denominator
        <<",\"width\":"<<result.bitmap.width<<",\"height\":"<<result.bitmap.height
        <<",\"alpha\":"<<(result.bitmap.has_alpha?"true":"false")<<",\"bytes\":"<<result.bitmap.pixels.size()
        <<",\"admitted_work_pixels\":"<<result.info.admitted_work_pixels<<",\"milliseconds\":"<<ms<<"}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
