#include "av1_obu.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
namespace {
using B=std::vector<std::uint8_t>;
void check(bool v){if(!v)throw std::runtime_error("AV1 OBU assertion");}
void reject(const B& b){try{(void)cpv::parse_av1_obus(b);}catch(const std::runtime_error&){return;}throw std::runtime_error("malformed OBU accepted");}
}
int main(){try{
    check(cpv::parse_av1_obus({}).empty());
    const B b{0x12,0,0x0a,2,0xaa,0xbb,0x36,0x58,1,0xcc,0x7a,0};
    const auto o=cpv::parse_av1_obus(b);
    check(o.size()==4&&o[0].type==2&&o[0].payload_size==0);
    check(o[1].type==1&&o[1].offset==2&&o[1].payload_offset==4&&o[1].payload_size==2);
    check(o[2].type==6&&o[2].extension&&o[2].temporal_id==2&&o[2].spatial_id==3&&o[2].header_size==3&&o[2].payload_offset==9);
    check(o[3].type==15&&o[3].offset==10);
    B longObu{0x32,0x80,0x01};longObu.resize(131,0);
    check(cpv::parse_av1_obus(longObu).front().payload_size==128);
    const B padded{0x7a,0x80,0x80,0x80,0x80,0x80,0x80,0x80,0};
    check(cpv::parse_av1_obus(padded).front().header_size==9);
    check(cpv::parse_av1_obus(B{0x42,0}).front().type==8);
    const std::vector<B> malformed{{0x8a,0},{0x0b,0},{0x08},{0x0e},{0x0e,1,0},{0x0a},{0x0a,0x80},{0x0a,2,1},{0x0a,0x80,0x80,0x80,0x80,0x10},{0x0a,0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80}};
    for(const auto& x:malformed)reject(x);
    B many;many.reserve(131074);for(unsigned i=0;i<65536;++i){many.push_back(0x12);many.push_back(0);}
    check(cpv::parse_av1_obus(many).size()==65536);many.push_back(0x12);many.push_back(0);reject(many);
    // Every truncation inside a single declared payload must be rejected.
    for(std::size_t n=1;n<longObu.size();++n)reject(B(longObu.begin(),longObu.begin()+n));
    std::cout<<"AV1 low-overhead OBU framing: offsets, extensions, LEB128, unknown type, 65536-count limit and malformed truncations PASS\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
