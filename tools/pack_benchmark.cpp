#include "asset_pack.hpp"
#include "deflate.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>
namespace fs=std::filesystem;
using namespace cpv::pack;
struct Entry{unsigned index;Bytes bytes;};
struct Ref{std::size_t offset,size;};
// Size-first, byte-exact ordering. Avoid GCC 13 vector spaceship/memcmp diagnostic.
struct ByteLess{
    bool operator()(const Bytes& a,const Bytes& b)const{
        if(a.size()!=b.size())return a.size()<b.size();
        for(std::size_t i=0;i<a.size();++i)if(a[i]!=b[i])return a[i]<b[i];
        return false;
    }
};
std::uint32_t be32(View b,std::size_t p){
    if(p>b.size()||b.size()-p<4)throw std::runtime_error("truncated PNG integer");
    return (std::uint32_t(b[p])<<24)|(std::uint32_t(b[p+1])<<16)|(std::uint32_t(b[p+2])<<8)|b[p+3];
}
std::uint32_t crc32(View b){
    std::uint32_t c=0xffffffffu;
    for(auto v:b){c^=v;for(unsigned i=0;i<8;++i)c=(c>>1)^((c&1)?0xedb88320u:0);}
    return c^0xffffffffu;
}
struct PngStats{std::size_t compressed=0,filtered=0;std::array<std::size_t,5> filters{};};
PngStats qualify_png(View b){
    constexpr std::array<std::uint8_t,8> sig={137,80,78,71,13,10,26,10};
    auto fail=[](){throw std::runtime_error("invalid PNG in original graphics corpus");};
    if(b.size()<8||!std::equal(sig.begin(),sig.end(),b.begin()))fail();
    std::size_t pos=8,w=0,h=0,channels=0;bool header=false,idat=false,closed=false,end=false;
    Bytes stream;
    while(pos<b.size()){
        if(b.size()-pos<12)fail();
        std::size_t n=be32(b,pos);
        if(n>b.size()-pos-12)fail();
        auto type=be32(b,pos+4);auto payload=b.subspan(pos+8,n);
        if(crc32(b.subspan(pos+4,n+4))!=be32(b,pos+8+n))fail();
        if(!header&&type!=0x49484452u)fail();
        if(type==0x49484452u){
            if(header||n!=13)fail();
            w=be32(payload,0);h=be32(payload,4);
            channels=payload[9]==2?3:payload[9]==6?4:0;
            if(!w||!h||!channels||payload[8]!=8||payload[10]||payload[11]||payload[12])fail();
            if(w>(limit-1)/channels)fail();
            std::size_t stride=w*channels+1;
            if(h>limit/stride)fail();
            header=true;
        }else if(type==0x49444154u){
            if(closed||n>limit-stream.size())fail();
            stream.insert(stream.end(),payload.begin(),payload.end());idat=true;
        }else{
            if(idat)closed=true;
            if(type==0x49454e44u){
                if(n||!idat||pos+12!=b.size())fail();
                end=true;break;
            }
        }
        pos+=n+12;
    }
    if(!header||!idat||!end)fail();
    const auto stride=w*channels+1;
    auto decoded=cpv::deflate::inflate_zlib(stream,h*stride);
    PngStats stats;stats.compressed=stream.size();stats.filtered=decoded.size();
    for(std::size_t y=0;y<h;++y){auto filter=decoded[y*stride];if(filter>4)fail();++stats.filters[filter];}
    // This verifies filtered scanline bytes, not PNG unfiltering or rendered pixels.
    auto recoded=cpv::deflate::encode_zlib(decoded,128);
    if(cpv::deflate::inflate_zlib(recoded,decoded.size())!=decoded)fail();
    return stats;
}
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
    if(argc!=2&&argc!=3)throw std::runtime_error("usage: cpv_pack_benchmark <capture directory> [clean source directory]");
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
    std::map<Bytes,Ref,ByteLess> unique;std::vector<Ref> refs;Bytes solid;
    std::size_t raw=0,rleTotal=0,lzTotal=0,individualBest=0,pngCount=0,pngCompressed=0,pngFiltered=0;
    std::array<std::size_t,5> filters{};
    std::ofstream report(dir/"compression.tsv");
    if(!report)throw std::runtime_error("report open failed");
    report<<"index\toriginal_bytes\tduplicate\tRLE_bytes\tLZSS16_bytes\tLZSS128_bytes\tLZSS512_bytes\tbest_bytes\n";
    for(std::size_t i=0;i<entries.size();++i){
        const auto& e=entries[i];
        if(e.index!=i)throw std::runtime_error("non-contiguous or duplicate asset index");
        if(fs::exists(dir/("graphics_"+std::to_string(e.index)+".png"))){
            auto stats=qualify_png(e.bytes);++pngCount;pngCompressed+=stats.compressed;pngFiltered+=stats.filtered;
            for(std::size_t f=0;f<filters.size();++f)filters[f]+=stats.filters[f];
        }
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
    using cpv::deflate::BlockMode;
    auto d16=cpv::deflate::encode_zlib(solid,16,BlockMode::fixed),d128=cpv::deflate::encode_zlib(solid,128,BlockMode::fixed),d512=cpv::deflate::encode_zlib(solid,512,BlockMode::fixed);
    auto y16=cpv::deflate::encode_zlib(solid,16,BlockMode::dynamic),y128=cpv::deflate::encode_zlib(solid,128,BlockMode::dynamic),y512=cpv::deflate::encode_zlib(solid,512,BlockMode::dynamic);
    verify(Method::deflate,y16,solid);verify(Method::deflate,y128,solid);verify(Method::deflate,y512,solid);
    verify(Method::deflate,d16,solid);verify(Method::deflate,d128,solid);verify(Method::deflate,d512,solid);
    Method method=Method::raw;const Bytes* chosen=&solid;
    auto choose=[&](Method m,const Bytes& v){if(v.size()<chosen->size()){chosen=&v;method=m;}};
    choose(Method::rle,r);choose(Method::lzss,a);choose(Method::lzss,b);choose(Method::lzss,c);
    choose(Method::huffman,h);choose(Method::lzss_huffman,ah);choose(Method::lzss_huffman,bh);choose(Method::lzss_huffman,ch);
    choose(Method::deflate,d16);choose(Method::deflate,d128);choose(Method::deflate,d512);
    choose(Method::deflate,y16);choose(Method::deflate,y128);choose(Method::deflate,y512);
    auto restored=decode(method,*chosen,solid.size());
    for(std::size_t i=0;i<refs.size();++i){
        auto ref=refs[i];if(ref.offset>restored.size()||ref.size>restored.size()-ref.offset||
            !std::equal(entries[i].bytes.begin(),entries[i].bytes.end(),restored.begin()+ref.offset))throw std::runtime_error("asset reference mismatch");
    }
    auto writeHeader=[&](const fs::path& path,Method selected,const Bytes& payload){
    std::ofstream header(path);
    if(!header)throw std::runtime_error("header open failed");
    header<<"#pragma once\n#include <cstdint>\nnamespace cpv::packed_graphics {\n"
          <<"inline constexpr std::uint8_t method="<<unsigned(selected)<<";\n"
          <<"inline constexpr std::uint32_t decoded_size="<<solid.size()<<";\n"
          <<"inline constexpr std::uint8_t data[]={\n";
    for(std::size_t i=0;i<payload.size();++i){header<<"0x"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(payload[i])<<",";if(i%24==23)header<<"\n";}
    header<<std::dec<<"\n};\nstruct Ref{std::uint32_t offset,size;};\ninline constexpr Ref assets[]={\n";
    for(auto ref:refs)header<<"{"<<ref.offset<<","<<ref.size<<"},\n";header<<"};\n}\n";
    if(!header)throw std::runtime_error("packed header write failed");
    };
    writeHeader(dir/"packed_graphics.hpp",method,*chosen);
    struct Candidate{const char* label;Method method;const Bytes* payload;};
    const Candidate candidates[]={{"raw",Method::raw,&solid},{"lzss",Method::lzss,&b},{"hybrid",Method::lzss_huffman,&bh},{"fixed",Method::deflate,&d128},{"dynamic",Method::deflate,&y128}};
    for(const auto& candidate:candidates){
        auto target=dir/"variants"/candidate.label;
        fs::create_directories(target);
        writeHeader(target/"packed_graphics.hpp",candidate.method,*candidate.payload);
    }
    if(argc==3){
        // Preserve the previously qualified dynamic-128 toolbar byte stream.
        if(entries.size()!=119||pngCount!=119)throw std::runtime_error("freeze requires the 119-image qualified corpus");
        const fs::path src=fs::path(argv[2])/"src";
        if(!fs::is_directory(src)||!fs::is_regular_file(src/"embedded_graphics.cpp")||
           fs::exists(src/"packed_graphics.hpp")||fs::exists(src/"packed_app_icon.hpp"))
            throw std::runtime_error("expected fresh clean source tree");
        const auto dynamic=cpv::deflate::inflate_zlib(y128,solid.size());
        for(std::size_t i=0;i<refs.size();++i){
            const auto ref=refs[i];
            if(ref.offset>dynamic.size()||ref.size>dynamic.size()-ref.offset||
               ref.size!=entries[i].bytes.size()||
               !std::equal(entries[i].bytes.begin(),entries[i].bytes.end(),dynamic.begin()+ref.offset))
                throw std::runtime_error("frozen dynamic asset reference mismatch");
        }
        const auto ico=read(dir/"candidate.ico");
        auto le16=[&](std::size_t p)->std::uint32_t{
            if(p>ico.size()||ico.size()-p<2)throw std::runtime_error("truncated ICO");
            return std::uint32_t(ico[p])|(std::uint32_t(ico[p+1])<<8);
        };
        auto le32=[&](std::size_t p)->std::uint32_t{return le16(p)|(le16(p+2)<<16);};
        const auto count=le16(4);
        if(le16(0)!=0||le16(2)!=1||count==0||6+16*count>ico.size())throw std::runtime_error("invalid ICO");
        for(std::size_t i=0;i<count;++i){
            const auto n=le32(6+16*i+8),o=le32(6+16*i+12);
            if(n==0||o<6+16*count||o>ico.size()||n>ico.size()-o)throw std::runtime_error("invalid ICO frame");
        }
        auto compressed=cpv::deflate::encode_zlib(ico,128,BlockMode::adaptive);
        auto deeper=cpv::deflate::encode_zlib(ico,512,BlockMode::adaptive);
        if(deeper.size()<compressed.size())compressed=std::move(deeper);
        verify(Method::deflate,compressed,ico);
        writeHeader(src/"packed_graphics.hpp",Method::deflate,y128);
        if(read(src/"packed_graphics.hpp")!=read(dir/"variants"/"dynamic"/"packed_graphics.hpp"))
            throw std::runtime_error("frozen header differs from qualified variant");
        std::ofstream icon(src/"packed_app_icon.hpp");
        if(!icon)throw std::runtime_error("icon header open failed");
        icon<<"#pragma once\n#include <cstdint>\nnamespace cpv::packed_app_icon {\n"
            <<"inline constexpr std::uint32_t decoded_size="<<ico.size()<<";\n"
            <<"inline constexpr std::uint8_t data[]={\n";
        for(std::size_t i=0;i<compressed.size();++i){
            icon<<"0x"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(compressed[i])<<",";
            if(i%24==23)icon<<"\n";
        }
        icon<<"\n};\n}\n";icon.close();
        if(!icon)throw std::runtime_error("icon header write failed");
        std::cout<<"Frozen dynamic graphics: 119/119 byte-exact PASS; compressed="<<y128.size()
                 <<"; ICO="<<ico.size()<<" -> "<<compressed.size()<<" bytes, exact roundtrip PASS\n";
    }
    std::ofstream summary(dir/"compression.txt");
    if(!summary)throw std::runtime_error("summary open failed");
    auto print=[&](std::ostream& o){
        o<<"Resources="<<entries.size()<<" unique="<<unique.size()<<"\n"
         <<"Original PNG IDAT qualification: "<<pngCount<<"/"<<entries.size()<<" PNG files, CRC32/Adler32/scanline bounds/filter values PASS; compressed="<<pngCompressed<<" filtered="<<pngFiltered<<"\n"
         <<"PNG filter counts: "<<filters[0]<<","<<filters[1]<<","<<filters[2]<<","<<filters[3]<<","<<filters[4]<<"\n"
         <<"Raw bytes="<<raw<<" deduplicated="<<solid.size()<<"\n"
         <<"Individual RLE="<<rleTotal<<" individual LZSS best="<<lzTotal<<" individual adaptive="<<individualBest<<"\n"
         <<"Solid RLE="<<r.size()<<" solid LZSS16="<<a.size()<<" solid LZSS128="<<b.size()<<" solid LZSS512="<<c.size()<<"\n"
         <<"Solid Huffman="<<h.size()<<" LZSS16+Huffman="<<ah.size()<<" LZSS128+Huffman="<<bh.size()<<" LZSS512+Huffman="<<ch.size()<<"\n"
         <<"Solid DEFLATE fixed 16="<<d16.size()<<" 128="<<d128.size()<<" 512="<<d512.size()<<"\n"
         <<"Solid DEFLATE dynamic 16="<<y16.size()<<" 128="<<y128.size()<<" 512="<<y512.size()<<"\n"
         <<"Selected solid method="<<name(method)<<" bytes="<<chosen->size()<<" refs_bytes="<<refs.size()*8<<" total_payload_and_refs="<<chosen->size()+refs.size()*8<<"\n"
         <<"All original resource bytes and duplicate references: byte-exact PASS "<<entries.size()<<"/"<<entries.size()<<"\n";
    };print(std::cout);print(summary);
    if(!report||!summary)throw std::runtime_error("report write failed");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
