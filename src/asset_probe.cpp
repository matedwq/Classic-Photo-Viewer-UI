// Diagnostic-only linked viewer variants. Never writes source files.
#include "asset_pack.hpp"
#include "deflate.hpp"
#include "packed_graphics.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
namespace fs=std::filesystem;
namespace pg=cpv::packed_graphics;
using namespace cpv::pack;
int verifyEmbeddedAssets(const wchar_t* source) noexcept{
    try{
        const View encoded(pg::data);
        Bytes storage;
        View decoded;
#if CPV_PROBE_METHOD == 0
        static_assert(pg::method==0);
        decoded=encoded;
#elif CPV_PROBE_METHOD == 2
        static_assert(pg::method==2);
        storage=decode_lzss(encoded,pg::decoded_size);decoded=storage;
#elif CPV_PROBE_METHOD == 4
        static_assert(pg::method==4);
        storage=decode_lzss_huffman(encoded,pg::decoded_size);decoded=storage;
#elif CPV_PROBE_METHOD == 5
        static_assert(pg::method==5);
        storage=cpv::deflate::inflate_zlib(encoded,pg::decoded_size);decoded=storage;
#else
#error Unsupported diagnostic method
#endif
        if(decoded.size()!=pg::decoded_size)return 21;
        const fs::path dir(source);
        unsigned index=0;
        for(auto ref:pg::assets){
            if(ref.offset>decoded.size()||ref.size>decoded.size()-ref.offset)return 22;
            auto name="graphics_"+std::to_string(index);
            auto path=dir/(name+".png");if(!fs::exists(path))path=dir/(name+".dib");
            if(fs::file_size(path)!=ref.size)return 23;
            std::ifstream f(path,std::ios::binary);if(!f)return 24;
            Bytes expected(std::istreambuf_iterator<char>(f),{});
            if(expected.size()!=ref.size||!std::equal(expected.begin(),expected.end(),decoded.begin()+ref.offset))return 25;
            ++index;
        }
        return index==119?0:26;
    }catch(...){return 27;}
}
