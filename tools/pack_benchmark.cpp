#include "asset_pack.hpp"
#include "deflate.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
namespace fs=std::filesystem;
using namespace cpv::pack;
struct Entry{unsigned index;Bytes bytes;};
struct Ref{std::size_t offset,size;};
Bytes read(const fs::path& p){
    if(fs::file_size(p)>limit)throw std::runtime_error("asset file too large");
    std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("cannot read asset");
    return Bytes(std::istreambuf_iterator<char>(f),{});
}
void verify(Method m,const Bytes& encoded,const Bytes& original){
    if(decode(m,encoded,original.size())!=original)throw std::runtime_error("roundtrip mismatch");
}
const char* name(Method m){switch(m){case Method::raw:return "raw";case Method::rle:return "rle";case Method::lzss:return "lzss";case Method::huffman:return "huffman";case Method::lzss_huffman:return "lzss+huffman";case Method::deflate:return "deflate";}return "?";}
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("usage: cpv_pack_benchmark <capture directory>");
    fs::path dir=argv[1];std::vector<Entry> entries;
    for(const auto& item:fs::directory_iterator(dir)){
        if(!item.is_regular_file())continue;
        auto p=item.path();auto stem=p.stem().string();
        if(stem.rfind("graphics_",0)!=0||(p.extension()!=".png"&&p.extension()!=".dib"))continue;
        auto suffix=stem.substr(9);std::size_t used=0;auto index=std::stoul(suffix,&used);
        if(used!=suffix.size()||index>100000)throw std::runtime_error("invalid asset index");
        entries.push_back({static_cast<unsigned>(index),read(p)});
    }
    std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.index<b.index;});
    if(entries.empty())throw std::runtime_error("no captured assets");
    std::map<Bytes,Ref> unique;std::vector<Ref> refs;Bytes solid;
    std::size_t raw=0,rleTotal=0,lzTotal=0,individualBest=0;
    std::ofstream report(dir/"compression.tsv");
    if(!report)throw std::runtime_error("report open failed");
    report<<"index\toriginal_bytes\tduplicate\tRLE_bytes\tLZSS16_bytes\tLZSS128_bytes\tLZSS512_bytes\tbest_bytes\n";
    for(std::size_t i=0;i<entries.size();++i){
        const auto& e=entries[i];
        if(e.index!=i)throw std::runtime_error("non-contiguous or duplicate asset index");
        raw+=e.bytes.size();auto found=unique.find(e.bytes);
        if(found!=unique.end()){refs.push_back(found->second);report<<e.index<<'\t'<<e.bytes.size()<<"\tyes\t0\t0\t0\t0\t0\n";continue;}
        if(e.bytes.size()>limit-solid.size())throw std::runtime_error("solid limit");
        Ref ref{solid.size(),e.bytes.size()};unique.emplace(e.bytes,ref);refs.push_back(ref);
        solid.insert(solid.end(),e.bytes.begin(),e.bytes.end());
        auto r=encode_rle(e.bytes),a=encode_lzss(e.bytes,16),b=encode_lzss(e.bytes,128),c=encode_lzss(e.bytes,512);
        verify(Method::rle,r,e.bytes);verify(Method::lzss,a,e.bytes);verify(Method::lzss,b,e.bytes);verify(Method::lzss,c,e.bytes);
        auto bestLz=std::min({a.size(),b.size(),c.size()});
        auto best=std::min({e.bytes.size(),r.size(),bestLz});
        rleTotal+=r.size();lzTotal+=bestLz;individualBest+=best;
        report<<e.index<<'\t'<<e.bytes.size()<<"\tno\t"<<r.size()<<'\t'<<a.size()<<'\t'<<b.size()<<'\t'<<c.size()<<'\t'<<best<<'\n';
    }
    auto r=encode_rle(solid),a=encode_lzss(solid,16),b=encode_lzss(solid,128),c=encode_lzss(solid,512);
    verify(Method::rle,r,solid);verify(Method::lzss,a,solid);verify(Method::lzss,b,solid);verify(Method::lzss,c,solid);
    auto h=encode_huffman(solid),ah=wrap_lzss_huffman(a),bh=wrap_lzss_huffman(b),ch=wrap_lzss_huffman(c);
    verify(Method::huffman,h,solid);verify(Method::lzss_huffman,ah,solid);verify(Method::lzss_huffman,bh,solid);verify(Method::lzss_huffman,ch,solid);
    auto d16=cpv::deflate::encode_zlib(solid,16),d128=cpv::deflate::encode_zlib(solid,128),d512=cpv::deflate::encode_zlib(solid,512);
    verify(Method::deflate,d16,solid);verify(Method::deflate,d128,solid);verify(Method::deflate,d512,solid);
    Method method=Method::raw;const Bytes* chosen=&solid;
    auto choose=[&](Method m,const Bytes& v){if(v.size()<chosen->size()){chosen=&v;method=m;}};
    choose(Method::rle,r);choose(Method::lzss,a);choose(Method::lzss,b);choose(Method::lzss,c);
    choose(Method::huffman,h);choose(Method::lzss_huffman,ah);choose(Method::lzss_huffman,bh);choose(Method::lzss_huffman,ch);
    choose(Method::deflate,d16);choose(Method::deflate,d128);choose(Method::deflate,d512);
    auto restored=decode(method,*chosen,solid.size());
    for(std::size_t i=0;i<refs.size();++i){
        auto ref=refs[i];if(ref.offset>restored.size()||ref.size>restored.size()-ref.offset||
            !std::equal(entries[i].bytes.begin(),entries[i].bytes.end(),restored.begin()+ref.offset))throw std::runtime_error("asset reference mismatch");
    }
    std::ofstream header(dir/"packed_graphics.hpp");
    if(!header)throw std::runtime_error("header open failed");
    header<<"#pragma once\n#include <cstdint>\nnamespace cpv::packed_graphics {\n"
          <<"inline constexpr std::uint8_t method="<<unsigned(method)<<";\n"
          <<"inline constexpr std::uint32_t decoded_size="<<solid.size()<<";\n"
          <<"inline constexpr std::uint8_t data[]={\n";
    for(std::size_t i=0;i<chosen->size();++i){header<<"0x"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned((*chosen)[i])<<",";if(i%24==23)header<<"\n";}
    header<<std::dec<<"\n};\nstruct Ref{std::uint32_t offset,size;};\ninline constexpr Ref assets[]={\n";
    for(auto ref:refs)header<<"{"<<ref.offset<<","<<ref.size<<"},\n";header<<"};\n}\n";
    std::ofstream summary(dir/"compression.txt");
    if(!summary)throw std::runtime_error("summary open failed");
    auto print=[&](std::ostream& o){
        o<<"Resources="<<entries.size()<<" unique="<<unique.size()<<"\n"
         <<"Raw bytes="<<raw<<" deduplicated="<<solid.size()<<"\n"
         <<"Individual RLE="<<rleTotal<<" individual LZSS best="<<lzTotal<<" individual adaptive="<<individualBest<<"\n"
         <<"Solid RLE="<<r.size()<<" solid LZSS16="<<a.size()<<" solid LZSS128="<<b.size()<<" solid LZSS512="<<c.size()<<"\n"
         <<"Solid Huffman="<<h.size()<<" LZSS16+Huffman="<<ah.size()<<" LZSS128+Huffman="<<bh.size()<<" LZSS512+Huffman="<<ch.size()<<"\n"
         <<"Solid DEFLATE fixed/stored 16="<<d16.size()<<" 128="<<d128.size()<<" 512="<<d512.size()<<"\n"
         <<"Selected solid method="<<name(method)<<" bytes="<<chosen->size()<<" refs_bytes="<<refs.size()*8<<" total_payload_and_refs="<<chosen->size()+refs.size()*8<<"\n"
         <<"All original resource bytes and duplicate references: byte-exact PASS "<<entries.size()<<"/"<<entries.size()<<"\n";
    };print(std::cout);print(summary);
    if(!report||!header||!summary)throw std::runtime_error("report write failed");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
