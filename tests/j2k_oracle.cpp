// Used by j2k_oracle.py. stdout is raw BGRA on Linux.
#include "j2k.hpp"
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc,char** argv)try{
    if(argc!=2)return 2;
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<unsigned char> b{std::istreambuf_iterator<char>(f),{}};
    auto image=cpv::decode_j2k(b);
    std::cout.write(reinterpret_cast<const char*>(image.pixels.data()),image.pixels.size());
    return std::cout?0:3;
}catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
