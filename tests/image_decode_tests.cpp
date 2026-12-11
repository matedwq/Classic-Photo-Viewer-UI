#include "image_decode.hpp"
#include <stdexcept>
#include <iostream>
#include <vector>
int main(){try{
    std::vector<std::uint8_t> b(58,0);
    b[0]='B';b[1]='M';b[2]=58;b[10]=54;b[14]=40;b[18]=1;b[22]=1;b[26]=1;b[28]=24;b[54]=17;b[55]=23;b[56]=41;
    auto im=cpv::decode_image(b);
    if(im.width!=1||im.height!=1||im.pixels!=std::vector<std::uint8_t>{17,23,41,255})throw std::runtime_error("BMP dispatch");
    // A 1x1 GIF87a, two global colors, LZW clear/index0/end.
    std::vector<std::uint8_t> gif={'G','I','F','8','7','a',1,0,1,0,0x80,0,0,41,23,17,0,0,0,0x2c,0,0,0,0,1,0,1,0,0,2,2,0x44,0x01,0,0x3b};
    auto g=cpv::decode_image(gif);
    if(!cpv::has_gif_signature(gif)||g.width!=1||g.height!=1||g.pixels!=std::vector<std::uint8_t>{17,23,41,255})throw std::runtime_error("GIF87a dispatch");
    gif[4]='9';if(cpv::decode_image(gif).pixels!=g.pixels)throw std::runtime_error("GIF89a dispatch");
    // BMFF brand routing must reject unsupported codecs, sequences, and
    // incomplete HEIF even if an extension would normally be supported.
    auto bmff=[](const char* brand){
        std::vector<std::uint8_t> v{0,0,0,16,'f','t','y','p',0,0,0,0,0,0,0,0};
        for(unsigned i=0;i<4;++i)v[8+i]=static_cast<std::uint8_t>(brand[i]);
        return v;
    };
    unsigned bmffRejected=0;
    for(const char* brand:{"heic","heix","mif1","avif","avis","hevc","msf1","isom"}){
        try{(void)cpv::decode_image(bmff(brand));}catch(const std::runtime_error&){++bmffRejected;}
    }
    if(bmffRejected!=8)throw std::runtime_error("invalid BMFF dispatch");
    unsigned rejected=0;
    for(const auto& invalid:std::vector<std::vector<std::uint8_t>>{{},{'P','N','G'},{255,216,255,217},{'B','M'},{137,80,78,71,13,10,26,10},{'G','I','F','8','9','a'},{'I','I',42,0},{'M','M',0,42},{'I','I',43,0},{'M','M',0,43}}){
        try{(void)cpv::decode_image(invalid);}catch(const std::runtime_error&){++rejected;}
    }
    if(rejected!=10)throw std::runtime_error("invalid dispatch");
    std::cout<<"Image dispatch BMP, GIF87a/89a and invalid signatures PASS; valid JPEG dispatch covered by Windows integration probe\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
