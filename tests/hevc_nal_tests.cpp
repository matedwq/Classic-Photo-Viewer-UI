#include "hevc_nal.hpp"
#include <iostream>
#include <stdexcept>
namespace{
using B=std::vector<std::uint8_t>;
void check(bool b){if(!b)throw std::runtime_error("HEVC NAL assertion");}
}
int main(){try{
    const B raw{0x42,0x01,0,0,3,0,0,3,1,0,0,3,3,0x80};
    const auto n=cpv::decode_hevc_nal(raw);
    check(n.type==33&&n.layer_id==0&&n.temporal_id==0);
    check(n.rbsp==B({0,0,0,0,1,0,0,3,0x80}));
    check(n.prevention_offsets==std::vector<std::uint32_t>({2,5,9}));
    const auto tail=cpv::decode_hevc_nal(B{0x26,1,0x80,0,0,3});
    check(tail.rbsp==B({0x80,0,0}));
    const B code{0xa7};cpv::HevcBits bits(code);
    check(bits.ue()==0&&bits.ue()==1&&bits.se()==-1);bits.trailing_bits();
    check(bits.remaining()==0);
    const B maxcode{0,0,0,0,0x80,0,0,0,0};cpv::HevcBits maxbits(maxcode);
    check(maxbits.ue()==0xffffffffu);
    // Every byte of length prefixes and NALs occupies a separate extent.
    B sample{0,static_cast<std::uint8_t>(raw.size())};sample.insert(sample.end(),raw.begin(),raw.end());
    sample.insert(sample.end(),{0,3,0x26,1,0x80});
    B storage;cpv::HeifItem item;item.located=true;item.total_size=sample.size();
    for(auto c:sample){item.extents.push_back({storage.size(),1});storage.push_back(c);storage.push_back(0xff);}
    unsigned seen=0;
    cpv::visit_hevc_sample(storage,item,2,[&](cpv::HevcNal&& v){check(v.type==(seen?19:33));++seen;});
    check(seen==2);
    unsigned rejected=0;
    for(const auto& v:{B{},B{0x80,1},B{0x42,0},B{0x42,1,0,0,1,0x80},B{0x42,1,0,0,3,4},B{0x42,1,0,0,3},B{0x42,1,0}}){
        try{(void)cpv::decode_hevc_nal(v);}catch(const std::runtime_error&){++rejected;}
    }
    const B zero{0};try{cpv::HevcBits x(zero);(void)x.ue();}catch(const std::runtime_error&){++rejected;}
    const B badalign{0xc0};try{cpv::HevcBits x(badalign);x.trailing_bits();}catch(const std::runtime_error&){++rejected;}
    try{cpv::visit_hevc_sample(storage,item,3,[](cpv::HevcNal&&){});}catch(const std::runtime_error&){++rejected;}
    check(rejected==10);
    std::cout<<"HEVC NAL/RBSP: header, EPB positions, split extents, Exp-Golomb, trailing bits and 10 rejects PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
