// Test-only file stream adapter; production snapshot I/O follows in h.1b.
#include "checksums.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
int main(int argc,char** argv){try{
    if(argc!=3)throw std::runtime_error("usage: checksum_probe input chunk");
    auto n=std::stoul(argv[2]);if(!n||n>1024*1024)throw std::runtime_error("chunk");
    std::ifstream in(argv[1],std::ios::binary);if(!in)throw std::runtime_error("open");
    std::vector<std::uint8_t> buf(n);cpv::ChecksumStream s;
    const auto start=std::chrono::steady_clock::now();
    while(in.read(reinterpret_cast<char*>(buf.data()),static_cast<std::streamsize>(buf.size()))||in.gcount())
        s.update(std::span<const std::uint8_t>(buf.data(),static_cast<std::size_t>(in.gcount())));
    if(in.bad()||!in.eof())throw std::runtime_error("read");
    auto q=s.digest();
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::cout<<q.bytes<<' '<<q.crc32<<' '<<q.md5<<' '<<q.sha1<<' '<<q.sha256<<' '<<q.sha512<<' '<<ms<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
