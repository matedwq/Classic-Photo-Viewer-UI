#include "install_payload.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace fs=std::filesystem;
struct Embedded {std::vector<std::uint8_t> bytes;std::string hash;};
Embedded read_payload(const fs::path& input,const fs::path& output,const cpv::install::Version& version,std::wstring_view filename){
    const auto size=fs::file_size(input);
    if(!size||size>cpv::install::payload_limit)throw std::runtime_error("Payload size exceeds installer limit");
    if(fs::exists(output)&&fs::equivalent(input,output))throw std::runtime_error("Input and output paths alias");
    std::ifstream source(input,std::ios::binary);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if(!source.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))||source.peek()!=std::char_traits<char>::eof())throw std::runtime_error("Payload changed while reading");
    const auto hash=cpv::install::sha256(bytes);
    cpv::install::validate_payload({bytes,hash,version,filename});
    return {std::move(bytes),hash};
}
void emit_array(std::ostream& target,std::string_view name,const Embedded& payload){
    target<<"inline constexpr std::uint8_t "<<name<<"_bytes[]={\n";
    constexpr char hex[]="0123456789abcdef";
    for(std::size_t i=0;i<payload.bytes.size();++i){auto c=payload.bytes[i];target<<"0x"<<hex[c>>4]<<hex[c&15]<<',';if(i%24==23)target<<'\n';}
    target<<"\n};\ninline constexpr char "<<name<<"_sha256[]=\""<<payload.hash<<"\";\n";
}
int embed(const fs::path& input,const fs::path& output,const std::string& version,const fs::path& remover,const fs::path& dll={}){
    const auto numeric=cpv::install::parse_version(version);
    const auto viewer=read_payload(input,output,numeric,cpv::install::viewer_filename);
    const auto uninstall=read_payload(remover,output,numeric,cpv::install::uninstall_filename);
    std::optional<Embedded> thumbnail;if(!dll.empty())thumbnail=read_payload(dll,output,numeric,cpv::install::thumbnail_filename);
    if(uninstall.bytes.size()+(thumbnail?thumbnail->bytes.size():0)>cpv::install::payload_limit-viewer.bytes.size())throw std::runtime_error("Combined payload exceeds installer limit");
    auto temporary=output;temporary+=L".tmp";
    std::ofstream target(temporary,std::ios::binary|std::ios::trunc);
    if(!target)throw std::runtime_error("Cannot create embedded payload header");
    target<<"// Generated from the built first-party payloads. Do not substitute bytes.\n#pragma once\n#include \"install_payload.hpp\"\n#include <optional>\nnamespace cpv::install::embedded {\n";
    emit_array(target,"viewer",viewer);emit_array(target,"uninstall",uninstall);if(thumbnail)emit_array(target,"thumbnail",*thumbnail);
    target<<"inline constexpr Version viewer_version={"<<numeric[0]<<','<<numeric[1]<<','<<numeric[2]<<','<<numeric[3]<<"};\ninline Payload viewer(){return {viewer_bytes,viewer_sha256,viewer_version,viewer_filename};}\n";
    target<<"inline Payload uninstaller(){return {uninstall_bytes,uninstall_sha256,viewer_version,uninstall_filename};}\n";
    if(thumbnail)target<<"inline std::optional<Payload> thumbnail(){return Payload{thumbnail_bytes,thumbnail_sha256,viewer_version,thumbnail_filename};}\n";
    else target<<"inline std::optional<Payload> thumbnail(){return std::nullopt;}\n";
    target<<"}\n";
    target.close();if(!target)throw std::runtime_error("Writing embedded payload failed");
    // CMake owns this output; replacement occurs only after a complete write.
    std::error_code ec;fs::remove(output,ec);if(ec)throw std::runtime_error("Cannot replace generated header");
    fs::rename(temporary,output);
    std::cout<<"Embedded viewer "<<version<<" AMD64 bytes="<<viewer.bytes.size()<<" sha256="<<viewer.hash<<'\n';
    if(thumbnail)std::cout<<"Embedded thumbnail "<<version<<" AMD64 bytes="<<thumbnail->bytes.size()<<" sha256="<<thumbnail->hash<<'\n';
    return 0;
}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){try{
    if(argc!=5&&argc!=6)throw std::runtime_error("Usage: cpv_embed_install_payload VIEWER_EXE OUTPUT_HPP FOUR_PART_VERSION UNINSTALL_EXE [THUMBNAIL_DLL]");
    std::string version;for(const auto* p=argv[3];*p;++p){if(*p>127)throw std::runtime_error("Invalid version");version+=static_cast<char>(*p);}
    return embed(argv[1],argv[2],version,argv[4],argc==6?fs::path(argv[5]):fs::path{});
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#else
int main(int argc,char** argv){try{
    if(argc!=5&&argc!=6)throw std::runtime_error("Usage: cpv_embed_install_payload VIEWER_EXE OUTPUT_HPP FOUR_PART_VERSION UNINSTALL_EXE [THUMBNAIL_DLL]");
    return embed(argv[1],argv[2],argv[3],argv[4],argc==6?fs::path(argv[5]):fs::path{});
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
