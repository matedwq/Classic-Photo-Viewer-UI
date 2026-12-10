#include "webp_vp8.hpp"
#include <stdexcept>
namespace cpv {
namespace {
[[noreturn]] void fail(const char* why){throw std::runtime_error(why);}
unsigned little(std::span<const std::uint8_t> b,std::size_t at,unsigned n){
    if(at>b.size()||n>b.size()-at||n>3)fail("VP8 little-endian bounds");
    unsigned v=0;for(unsigned i=0;i<n;++i)v|=unsigned(b[at+i])<<(8*i);return v;
}
}
Vp8Bool::Vp8Bool(std::span<const std::uint8_t> bytes):bytes_(bytes){
    if(bytes.empty()||bytes.size()>256u*1024u*1024u)fail("VP8 boolean partition size");
    value_=bytes.front();
}
bool Vp8Bool::read(unsigned probability){
    if(probability>255)fail("VP8 probability");
    const unsigned split=1+((range_-1)*probability>>8);
    const bool one=value_>=split;
    if(one){value_-=split;range_-=split;}else range_=split;
    while(range_<128){
        if(bit_/8>=bytes_.size())fail("VP8 truncated boolean partition");
        range_*=2;
        value_=2*value_+((bytes_[bit_/8]>>(7-bit_%8))&1u);
        ++bit_;
    }
    return one;
}
unsigned Vp8Bool::literal(unsigned n){
    if(n>24)fail("VP8 literal width");
    unsigned v=0;while(n--)v=2*v+unsigned(read());return v;
}
int Vp8Bool::signed_literal(unsigned n){
    const int v=static_cast<int>(literal(n));return read()?-v:v;
}
Vp8Header read_vp8_header(std::span<const std::uint8_t> b){
    if(b.size()<11||b.size()>256u*1024u*1024u)fail("VP8 frame size");
    const auto tag=little(b,0,3);
    if((tag&1)||!(tag&16)||((tag>>1)&7)>3||b[3]!=0x9d||b[4]!=1||b[5]!=0x2a)
        fail("VP8 visible keyframe required");
    Vp8Header h;
    h.version=(tag>>1)&7;
    const auto x=little(b,6,2),y=little(b,8,2);
    h.width=x&0x3fff;h.height=y&0x3fff;h.horizontal_scale=x>>14;h.vertical_scale=y>>14;
    if(!h.width||!h.height||std::uint64_t(h.width)*h.height>256u*1024u*1024u/4)
        fail("VP8 canvas budget");
    const std::size_t control_size=tag>>5;
    if(!control_size||control_size>b.size()-10)fail("VP8 control partition bounds");
    h.control={10,control_size};
    Vp8Bool rd(b.subspan(10,control_size));
    h.color_space=rd.read();h.clamping=rd.read();
    h.segmented=rd.read();
    if(h.segmented){
        h.update_map=rd.read();h.update_features=rd.read();
        if(h.update_features){
            h.absolute=rd.read();
            for(auto& v:h.segment_quant)if(rd.read())v=rd.signed_literal(7);
            for(auto& v:h.segment_filter)if(rd.read())v=rd.signed_literal(6);
        }
        if(h.update_map)for(auto& p:h.segment_prob)if(rd.read())p=rd.literal(8);
    }
    h.simple_filter=rd.read();h.filter_level=rd.literal(6);h.sharpness=rd.literal(3);
    h.filter_deltas=rd.read();
    if(h.filter_deltas){
        h.update_filter_deltas=rd.read();
        if(h.update_filter_deltas){
            for(auto& v:h.ref_delta)if(rd.read())v=rd.signed_literal(6);
            for(auto& v:h.mode_delta)if(rd.read())v=rd.signed_literal(6);
        }
    }
    const unsigned partitions=1u<<rd.literal(2);
    h.quantizer=rd.literal(7);
    for(auto& v:h.quant_delta)if(rd.read())v=rd.signed_literal(4);
    h.refresh_entropy=rd.read();
    const auto table=10+control_size;
    const auto table_size=3u*(partitions-1);
    if(table_size>b.size()-table)fail("VP8 coefficient partition table");
    std::size_t p=table+table_size;
    for(unsigned i=0;i<partitions;++i){
        const std::size_t n=i+1==partitions?b.size()-p:little(b,table+i*3,3);
        if(n>b.size()-p)fail("VP8 coefficient partition bounds");
        h.coefficients.push_back({p,n});p+=n;
    }
    return h;
}
}
