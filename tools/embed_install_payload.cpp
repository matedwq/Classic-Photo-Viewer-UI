#include "install_payload.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace fs=std::filesystem;
int embed(const fs::path& input,const fs::path& output,const std::string& version){
    const auto size=fs::file_size(input);
    if(!size||size>cpv::install::payload_limit)throw std::runtime_error("Payload size exceeds installer limit");
    if(fs::exists(output)&&fs::equivalent(input,output))throw std::runtime_error("Input and output paths alias");
    std::ifstream source(input,std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if(!source.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))||source.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Payload changed while reading");
    const auto numeric=cpv::install::parse_version(version);
    const auto hash=cpv::install::sha256(bytes);
    cpv::install::validate_payload({bytes,hash,numeric,cpv::install::viewer_filename});
    auto temporary=output;temporary+=L".tmp";
    std::ofstream target(temporary,std::ios::binary|std::ios::trunc);
    if(!target)throw std::runtime_error("Cannot create embedded payload header");
    target<<"// Generated from the built viewer. Do not edit or substitute payload bytes.\n#pragma once\n#include \"install_payload.hpp\"\nnamespace cpv::install::embedded {\ninline constexpr std::uint8_t viewer_bytes[]={\n";
    constexpr char hex[]="0123456789abcdef";
    for(std::size_t i=0;i<bytes.size();++i){auto c=bytes[i];target<<"0x"<<hex[c>>4]<<hex[c&15]<<',';if(i%24==23)target<<'\n';}
    target<<"\n};\ninline constexpr char viewer_sha256[]=\""<<hash<<"\";\ninline constexpr Version viewer_version={"<<numeric[0]<<','<<numeric[1]<<','<<numeric[2]<<','<<numeric[3]<<"};\ninline Payload viewer(){return {viewer_bytes,viewer_sha256,viewer_version,viewer_filename};}\n}\n";
    target.close();if(!target)throw std::runtime_error("Writing embedded payload failed");
    // CMake owns this output; replacement occurs only after a complete write.
    std::error_code ec;fs::remove(output,ec);if(ec)throw std::runtime_error("Cannot replace generated header");
    fs::rename(temporary,output);
    std::cout<<"Embedded viewer "<<version<<" AMD64 bytes="<<bytes.size()<<" sha256="<<hash<<'\n';return 0;
}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){try{
    if(argc!=4)throw std::runtime_error("Usage: cpv_embed_install_payload VIEWER_EXE OUTPUT_HPP FOUR_PART_VERSION");
    std::string version;for(const auto* p=argv[3];*p;++p){if(*p>127)throw std::runtime_error("Invalid version");version+=static_cast<char>(*p);}
    return embed(argv[1],argv[2],version);
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#else
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("Usage: cpv_embed_install_payload VIEWER_EXE OUTPUT_HPP FOUR_PART_VERSION");
    return embed(argv[1],argv[2],argv[3]);
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
