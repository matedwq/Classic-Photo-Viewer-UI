#include "bmp.hpp"
#ifdef CPV_PIXEL_OPS
#include "raw_parallel.hpp"
#endif
#include "pixel_ops.hpp"
#include "jpeg.hpp"
#include "png.hpp"
#include <array>
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
namespace cpv {
static Image read_bmp(std::span<const std::uint8_t> b,bool* recovery) {
    auto fail=[] { throw std::runtime_error("Unsupported or malformed BMP"); };
    auto u16=[&](std::size_t p){return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8);};
    auto u32=[&](std::size_t p){return u16(p)|(u16(p+2)<<16);};
    // The first OS/2 bitmap-array entry has a 14-byte BA header.
    // Its BM data offset is absolute, including that header.
    unsigned base=0;
    if(b.size()>=14&&b[0]=='B'&&b[1]=='A'){
        base=14;
        b=b.subspan(base);
    }
    if(b.size()<26||b[0]!='B'||b[1]!='M')fail();
    if(u32(10)<base)fail();
    const auto offset=u32(10)-base,dib=u32(14);
    const bool core=dib==12,shortOs2=dib==16;
    if((!core&&!shortOs2&&dib<40)||std::uint64_t(dib)+14>offset||offset>b.size())fail();
    const auto w=core?u16(18):u32(18),rawh=core?u16(20):u32(22);
    auto depth=u16(core?24:28);
    const auto compression=core||shortOs2?0u:u32(30);
    const auto planes=u16(core?22:26);
    const bool top=(rawh&0x80000000u)!=0;
    const auto h=top?0u-rawh:rawh;
    if(planes!=1||!(depth==0||depth==1||depth==2||depth==4||depth==8||depth==16||depth==24||depth==32||depth==64)){
        // A corrupt indexed header is recoverable only with one unambiguous
        // layout. Require independent agreement of palette, stride and sizes.
        if(!recovery||dib!=40||compression||!w||!h||std::uint64_t(w)*h>64ull*1024*1024||
           u32(2)!=b.size()||u32(34)!=b.size()-offset)fail();
        unsigned inferred=0;
        for(unsigned bits:{1u,2u,4u,8u}){
            if((1u<<bits)!=u32(46)||offset!=54+4*(1u<<bits))continue;
            if(((std::uint64_t(w)*bits+31)/32)*4*h==b.size()-offset)inferred=bits;
        }
        if(!inferred||(planes!=1&&depth!=inferred))fail();
        depth=inferred;*recovery=true;
    }
    const bool indexed=depth==1||depth==2||depth==4||depth==8;
    const bool os2=depth==24&&dib==64&&compression==4;
    const bool rle=os2||(compression==1&&depth==8)||(compression==2&&depth==4);
    const bool fields=(compression==3||compression==6)&&(depth==16||depth==32);
    const std::uint64_t stride=((std::uint64_t(w)*depth+31)/32)*4;
    const std::uint64_t pixels=std::uint64_t(w)*h;
    if(!depth&&dib>=40&&dib!=64&&(compression==4||compression==5)){
        const auto length=u32(34);
        if(!w||!h||top||pixels>64ull*1024*1024||u16(26)!=1||!length||length>b.size()-offset)fail();
        auto data=b.subspan(offset,length);
        if(compression==4)return decode_bmp_jpeg(data,w,h);
        if(data.size()<33||!has_png_signature(data))fail();
        auto big=[&](unsigned i){return (unsigned(data[i])<<24)|(unsigned(data[i+1])<<16)|
                                       (unsigned(data[i+2])<<8)|data[i+3];};
        if(big(16)!=w||big(20)!=h)fail();
        return decode_png(data);
    }
    // Some encoders omit only the final scanline padding. All sample
    // bytes still have to be present before a pixel access.
    const auto rowBytes=(std::uint64_t(w)*depth+7)/8;
    if(!w||!h||pixels>64ull*1024*1024||
       (!indexed&&depth!=16&&depth!=24&&depth!=32&&depth!=64)||
       (compression&&!rle&&!fields))fail();
    const bool shortened=!rle&&stride*(h-1)+rowBytes>b.size()-offset;
    if(shortened){
        // A truncated BI_RGB file can still carry complete pixels. Keep
        // the declared origin, row order and canvas. Missing pixels stay
        // transparent, including any incomplete final BGR triple.
        const auto available=b.size()-offset;
        if(!recovery||base||dib<40||(compression&&!fields)||available<rowBytes||
           u32(2)!=offset+stride*h||(u32(34)&&u32(34)!=stride*h))fail();
        *recovery=true;
    }
    if(shortened&&depth==24){
        const auto available=b.size()-offset;
        Image out{w,h,std::vector<std::uint8_t>(std::size_t(pixels)*4)};
        const auto lines=unsigned((available+stride-1)/stride);
        auto expand=[&](unsigned begin,unsigned end){
            for(unsigned i=begin;i<end;++i){
                const auto row=std::size_t(stride)*i;
                const auto count=unsigned(std::min<std::size_t>(w,(available-row)/3));
                if(count)pixel_ops::expand24(b.data()+offset+row,
                    out.pixels.data()+4*std::size_t(top?i:h-1-i)*w,count,false);
            }
        };
#ifdef CPV_PIXEL_OPS
        if(available>=4500000)raw::rows(lines,w,expand);
        else
#endif
        expand(0,lines);
        return out;
    }
    if(recovery&&!base&&dib==40&&depth==8&&compression==1&&!top&&
       u32(2)<256&&u32(2)<b.size()&&u32(46)>1&&u32(46)<=256&&u32(50)==u32(46)&&
       offset==((54+4*u32(46))&255)&&offset<54+4*u32(46)&&
       u32(34)==b.size()-offset&&u32(34)>stride*h){
        // Some carved resources start inside the original colour table.
        // The nominal RLE size covers unrelated records. Locate the end
        // of a contiguous index plane only at a verified next DIB header.
        // No valid palette survives, so display indices in grey and mark
        // the result partial. Never interpret following resources as RLE.
        const auto size=std::size_t(stride)*h;
        for(std::size_t start=54;start<=54+4*u32(46)&&start+size+40<=b.size();++start){
            const auto next=start+size;
            if(u32(next)!=40||u16(next+12)!=1||u16(next+14)!=8||
               u32(next+16)>1||!u32(next+4)||!u32(next+8)||!u32(next+20)||
               u32(next+20)>b.size()-next-40||u32(next+32)>256||
               std::uint64_t(u32(next+4))*u32(next+8)>64ull*1024*1024)continue;
            auto data=b.subspan(start,size);
            const auto count=u32(46);
            if(*std::max_element(data.begin(),data.end())>=count)fail();
            Image out{w,h,std::vector<std::uint8_t>(std::size_t(pixels)*4,255)};
            for(unsigned y=0;y<h;++y){
                const auto src=data.data()+std::size_t(stride)*(h-1-y);
                auto dst=out.pixels.data()+4*std::size_t(y)*w;
                for(unsigned x=0;x<w;++x,dst+=4)
                    dst[0]=dst[1]=dst[2]=std::uint8_t((src[x]*255u+(count-1)/2)/(count-1));
            }
            *recovery=true;
            return out;
        }
    }
    using Color=std::array<std::uint8_t,4>;
    std::array<Color,256> palette{};
    unsigned colors=0;
    if(indexed){
        colors=core||shortOs2?0:u32(46);
        const unsigned step=core?3:4;
        const unsigned room=(offset-14-dib)/step;
        if(!colors)colors=std::min(1u<<depth,room);
        // Discard impossible counts. Every index is still checked against
        // the physically available entries, including after RLE expansion.
        if(colors>(1u<<depth)&&room)colors=std::min(room,1u<<depth);
        if(colors>room)fail();
        colors=std::min(colors,1u<<depth);
        for(unsigned i=0;i<colors;++i){
            auto p=14+dib+i*step;
            palette[i]={b[p],b[p+1],b[p+2],255};
        }
    }
    struct Channel{unsigned shift{},range{};};
    std::array<Channel,4> channels{};
    if(fields||depth==16){
        unsigned used=0;
        const unsigned count=fields&&(dib>=56||compression==6)?4:3;
        if(fields&&(offset<54+4*count||(dib!=40&&dib<40+4*count)))fail();
        for(unsigned i=0;i<count;++i){
            const auto mask=fields?u32(54+(i==3?3:2-i)*4):31u<<(i*5);
            if(!mask&&i==3&&compression==3)continue;
            // Two 8-bit channels with no blue component (RGB 8-8-0).
            if(!i&&!mask&&depth==16&&compression==3&&u32(54)==0xff00&&u32(58)==0xff)continue;
            if(!mask||(mask&used)||(depth==16&&mask>65535))fail();
            used|=mask;
            unsigned shift=std::countr_zero(mask),range=mask>>shift;
            if(range&(range+1))fail();
            channels[i]={shift,range};
        }
    }
    Image out{w,h,std::vector<std::uint8_t>(static_cast<std::size_t>(pixels*4))};
    bool hasIndex=false;
    auto set=[&](std::size_t pos,unsigned index){
        if(index>=colors){
            if(!recovery||!colors)fail();
            *recovery=true;
            return; // Invalid palette references have no source colour.
        }
        hasIndex=true;
        std::copy_n(palette[index].data(),4,out.pixels.data()+4*pos);
    };
    if(rle){
        // Delta escapes and short lines leave pixels at palette index zero.
        if(os2){
            for(std::size_t i=0;i<pixels;++i)out.pixels[4*i+3]=255;
        }else for(std::size_t i=0;i<pixels;++i)set(i,0);
        hasIndex=false;
        std::size_t pos=offset;
        bool skipLine=false;
        unsigned x=0,y=0;
        auto get=[&]() -> unsigned {if(pos>=b.size())fail();return b[pos++];};
        for(;;){
            // At a command boundary, an interrupted RLE stream may have
            // whole rows. Leave the unencoded remainder transparent.
            if(recovery&&!os2&&hasIndex&&b.size()-pos<2&&(y||x==w)){
                const auto done=y+unsigned(x==w&&y<h);
                const auto boundary=std::size_t(top?done:h-done)*w*4;
                if(top)std::fill(out.pixels.begin()+boundary,out.pixels.end(),0);
                else std::fill(out.pixels.begin(),out.pixels.begin()+boundary,0);
                *recovery=true;return out;
            }
            unsigned n=get(),value=get();
            if(!n&&value==1){
                if(recovery&&*recovery&&!hasIndex)fail();
                return out;
            }
            if(y>=h){
                if(!os2&&recovery&&*recovery&&hasIndex)return out;
                fail();
            }
            if(!n&&!value){x=0;skipLine=false;++y;continue;}
            if(!n&&value==2){
                const auto dx=get(),dy=get();
                if(skipLine||dx>=w-x||dy>=h-y){
                    if(!recovery||os2)fail();
                    *recovery=skipLine=true;
                }else{x+=dx;y+=dy;}
                continue;
            }
            const auto length=n?n:value;
            if(skipLine){
                // Only consume complete command payloads up to the next EOL.
                const auto advance=n?0u:((length*depth+15)/16)*2;
                if(advance>b.size()-pos)fail();
                pos+=advance;
                continue;
            }
            if(length>w-x){
                if(!recovery||os2)fail();
                *recovery=true;
            }
            auto dst=std::size_t(top?y:h-1-y)*w+x;
            if(os2){
                // OS/2 2.x RLE24 uses BGR triples in encoded and literal runs.
                Color color{std::uint8_t(value),0,0,255};
                for(unsigned i=0;i<length;++i){
                    if(!n)color[0]=std::uint8_t(get());
                    if(!n||!i){color[1]=std::uint8_t(get());color[2]=std::uint8_t(get());}
                    std::copy(color.begin(),color.end(),out.pixels.data()+4*(dst+i));
                }
                x+=length;
                if(!n&&(length&1))get();
                continue;
            }
            unsigned packed=value;
            for(unsigned i=0;i<length;++i){
                if(!n&&(depth==8||!(i&1)))packed=get();
                const unsigned index=depth==8?packed:(i&1?packed&15:packed>>4);
                if(x<w){set(dst+i,index);++x;}
            }
            if(!n&&(((length*depth+7)/8)&1))get();
        }
    }
#ifdef CPV_PIXEL_OPS
    if(depth==24&&!fields&&std::uint64_t(w)*h>=1500000){
        raw::rows(h,w,[&](unsigned first,unsigned end){
            for(auto y=first;y<end;++y){
                auto row=offset+std::size_t(stride)*(top?y:h-1-y);
                pixel_ops::expand24(b.data()+row,out.pixels.data()+std::size_t(y)*w*4,w,false);
            }
        });
        return out;
    }
#endif
    for(unsigned y=0;y<h;++y){
        const auto row=offset+static_cast<std::size_t>(stride*(top?y:h-1-y));
        auto* dst=out.pixels.data()+std::size_t(y)*w*4;
        if(row>=b.size())continue;
        const auto complete=unsigned(std::min<std::uint64_t>(w,8ull*(b.size()-row)/depth));
        if(depth==64){
            // OS/2 and GDI+ s2.13 linear BGRA, including signed headroom.
            static const auto srgb=[]{
                std::array<std::uint8_t,8193> table{};
                for(unsigned i=0;i<table.size();++i){
                    const double t=i/8192.;
                    table[i]=std::uint8_t(0.5+255*(t<=.0031308?12.92*t:1.055*std::pow(t,1/2.4)-.055));
                }
                return table;
            }();
            for(unsigned x=0;x<complete;++x,dst+=4)for(unsigned k=0;k<4;++k){
                auto v=u16(row+8*x+2*k);
                v=(v&32768)?0:std::min(v,8192u);
                dst[k]=k==3?std::uint8_t((v*255+4096)/8192):srgb[v];
            }
            continue;
        }
        if(depth==24&&!fields){
            const auto* src=b.data()+row;
            pixel_ops::expand24(src,dst,w,false);
            continue;
        }
        for(unsigned x=0;x<complete;++x,dst+=4){
            if(indexed){
                unsigned bit=x*depth;
                set(std::size_t(y)*w+x,(b[row+bit/8]>>(8-depth-bit%8))&((1u<<depth)-1));
            }else if(fields||depth==16){
                const auto pixel=depth==16?u16(row+2*x):u32(row+4*x);
                for(unsigned i=0;i<4;++i){
                    auto [shift,range]=channels[i];
                    std::uint64_t v=(pixel>>shift)&range;
                    dst[i]=static_cast<std::uint8_t>(range?(v*255+range/2)/range:(i==3?255:0));
                }
            }else{
                const auto src=b.data()+row+x*(depth/8);
                dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];dst[3]=255;
            }
        }
    }
    if(indexed&&!hasIndex)fail();
    return out;
}
Image decode_bmp(std::span<const std::uint8_t> b){return read_bmp(b,nullptr);}
Image decode_bmp_for_display(std::span<const std::uint8_t> b,bool& partial){
    partial=false;
    return read_bmp(b,&partial);
}
}
