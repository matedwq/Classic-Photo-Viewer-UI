#pragma once
#include "../../gif_palette.hpp"
#include "neon.hpp"
#include <stdexcept>

namespace cpv::gif_detail {
// Validate the entire rectangle before changing the canvas. For a binary
// alpha value at least one of a and its bitwise complement is zero.
inline bool binary_opaque(std::span<const std::uint8_t> pixels){
    auto all=vdupq_n_u8(255),invalid=vdupq_n_u8(0);
    std::size_t i=0;
    for(;i+64<=pixels.size();i+=64){
        const auto a=vld4q_u8(pixels.data()+i).val[3];
        all=vandq_u8(all,a);
        invalid=vorrq_u8(invalid,vminq_u8(a,vmvnq_u8(a)));
    }
    if(vmaxvq_u8(invalid))throw std::runtime_error("GIF nonbinary alpha");
    bool opaque=vminvq_u8(all)==255;
    for(i+=3;i<pixels.size();i+=4){
        if(!pixels[i])opaque=false;
        else if(pixels[i]!=255)throw std::runtime_error("GIF nonbinary alpha");
    }
    return opaque;
}

// The validated high byte is either 00 or ff in each BGRA word. Selecting
// all four bytes preserves the old canvas even for transparent coloured RGB.
inline void overlay16(const std::uint8_t* src,std::uint8_t* dst) noexcept{
    for(unsigned i=0;i<64;i+=16){
        const auto p=vld1q_u8(src+i);
        const auto mask=vreinterpretq_u8_s32(vshrq_n_s32(vreinterpretq_s32_u8(p),31));
        vst1q_u8(dst+i,vbslq_u8(mask,p,vld1q_u8(dst+i)));
    }
}

inline unsigned indexed_overlay(const std::uint8_t* src,std::uint8_t* dst,unsigned width,
                                std::span<const Colour> palette,std::uint8_t transparent) noexcept{
    unsigned x=0;
    const auto skip=vdupq_n_u8(transparent);
    for(;x+16<=width;x+=16){
        const auto clear=vceqq_u8(vld1q_u8(src+x),skip);
        if(vminvq_u8(clear)){
#ifdef __APPLE__
            // A transparent rectangle often spans hundreds of unchanged
            // pixels. Skip only complete, fully checked groups of indices.
            while(x+80<=width){
                auto v=vld1q_u8_x4(src+x+16);
                auto diff=veorq_u8(v.val[0],skip);
                for(unsigned j=1;j<4;++j)diff=vorrq_u8(diff,veorq_u8(v.val[j],skip));
                if(vmaxvq_u8(diff))break;
                x+=64;
            }
#endif
            continue;
        }
        if(!vmaxvq_u8(clear)){
#ifdef __APPLE__
            // Let an opaque stretch use the full palette kernel. A
            // transparent index anywhere in the group stops the run.
            unsigned end=x+16;
            while(end+64<=width){
                const auto block=vld1q_u8_x4(src+end);
                auto mask=vceqq_u8(block.val[0],skip);
                for(unsigned j=1;j<4;++j)mask=vorrq_u8(mask,vceqq_u8(block.val[j],skip));
                if(vmaxvq_u8(mask))break;
                end+=64;
            }
            expand(src+x,dst+4*x,end-x,palette);
            x=end-16;
#else
            expand(src+x,dst+4*x,16,palette);
#endif
        }else{
            std::uint8_t pixels[64];
            expand(src+x,pixels,16,palette);
            overlay16(pixels,dst+4*x);
        }
    }
    return x;
}
}
