#include "deflate.hpp"
#include "packed_app_icon.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <exception>
int wmain(int argc,wchar_t** argv){
    try{
        if(argc!=2)return 2;
        const auto bytes=cpv::deflate::inflate_zlib(cpv::packed_app_icon::data,cpv::packed_app_icon::decoded_size);
        std::ofstream out(std::filesystem::path(argv[1]),std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        out.close();
        return out?0:3;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 4;}
}
