#include "pixel_ops.hpp"
#if defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#elif defined(_M_ARM64) && defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <cstring>
#include "decode_policy.hpp"
#include "png.hpp"
#include "photo_detail.hpp"
#include "professional.hpp"
#ifdef CPV_PIXEL_OPS
#include "professional_internal.hpp"
#include "heif_icc.hpp"
#endif
#include "deflate.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <stdexcept>
namespace cpv {
namespace {
using pack::View;using pack::Bytes;
[[noreturn]] void bad(){throw std::runtime_error("invalid or unsupported PNG");}
std::uint32_t be32(View b,std::size_t p){
    if(p>b.size()||b.size()-p<4)bad();
    return (std::uint32_t(b[p])<<24)|(std::uint32_t(b[p+1])<<16)|(std::uint32_t(b[p+2])<<8)|b[p+3];
}
}
std::uint32_t image_crc32(View b) noexcept{
#if (defined(__APPLE__) && defined(__aarch64__) && defined(__ARM_FEATURE_CRC32)) || \
    (defined(_M_ARM64) && defined(_MSC_VER) && !defined(__clang__))
    // PNG uses the IEEE polynomial. CRC32 is optional on Windows ARM64.
#ifdef _WIN32
    static const bool available=IsProcessorFeaturePresent(PF_ARM_V8_CRC32_INSTRUCTIONS_AVAILABLE)!=FALSE;
#else
    constexpr bool available=true;
#endif
    if(available&&!decode_policy.scalar){
        std::uint32_t state=~0u;
#ifdef __APPLE__
        // Four independent IEEE CRC streams keep the ARM checksum unit
        // busy even when the PNG contains just one long IDAT or fdAT.
        // Shift a partial remainder by 512 zero bytes to append a lane
        // whose initial remainder was zero. Only the first lane is seeded.
        static constexpr auto advance=[]{
            std::array<std::uint32_t,32> columns{};
            unsigned column=1;
            for(unsigned i=0;i<4096;++i)column=(column>>1)^((column&1)?0xedb88320u:0);
            columns[0]=column;
            for(unsigned i=1;i<32;++i){
                unsigned bit=column>>31;
                column=((column^(bit?0xedb88320u:0))<<1)|bit;
                columns[i]=column;
            }
            std::array<std::array<std::uint32_t,256>,4> table{};
            for(unsigned j=0;j<4;++j)for(unsigned v=1;v<256;++v)
                for(unsigned k=0;k<8;++k)if(v&(1u<<k))table[j][v]^=columns[8*j+k];
            return table;
        }();
        auto join=[](unsigned a,unsigned next){
            return advance[0][a&255]^advance[1][(a>>8)&255]^advance[2][(a>>16)&255]^advance[3][a>>24]^next;
        };
        while(b.size()>=2048){
            unsigned second=0,third=0,last=0;
            for(unsigned i=0;i<512;i+=8){
                auto load=[&](unsigned offset){
                    std::uint64_t value;
                    std::memcpy(&value,b.data()+offset+i,8);
                    return value;
                };
                state=__crc32d(state,load(0));
                second=__crc32d(second,load(512));
                third=__crc32d(third,load(1024));
                last=__crc32d(last,load(1536));
            }
            state=join(join(join(state,second),third),last);
            b=b.subspan(2048);
        }
#endif
        while(b.size()>=8){
            std::uint64_t word;
            std::memcpy(&word,b.data(),8);
            state=__crc32d(state,word);
            b=b.subspan(8);
        }
        for(auto v:b)state=__crc32b(state,v);
        return ~state;
    }
#endif
    // Eight independent lookups per block remove the serial byte dependency.
    static constexpr auto t=[]{
        std::array<std::array<std::uint32_t,256>,8> a{};
        for(unsigned i=0;i<256;++i){
            unsigned v=i;
            for(unsigned k=0;k<8;++k)v=(v>>1)^((v&1)?0xedb88320u:0);
            a[0][i]=v;
        }
        for(unsigned k=1;k<8;++k)for(unsigned i=0;i<256;++i){
            auto v=a[k-1][i];a[k][i]=(v>>8)^a[0][v&255];
        }
        return a;
    }();
    std::uint32_t c=~0u;
    while(b.size()>=8){
        c=t[7][(c^b[0])&255]^t[6][((c>>8)^b[1])&255]^t[5][((c>>16)^b[2])&255]^t[4][(c>>24)^b[3]]
          ^t[3][b[4]]^t[2][b[5]]^t[1][b[6]]^t[0][b[7]];
        b=b.subspan(8);
    }
    for(auto v:b)c=(c>>8)^t[0][(c^v)&255];
    return ~c;
}
namespace {
unsigned paeth(int a,int b,int c){
    const int p=a+b-c,pa=std::abs(p-a),pb=std::abs(p-b),pc=std::abs(p-c);
    const bool preferLeft=pa<=pb;
    return unsigned(std::min(pa,pb)<=pc?(preferLeft?a:b):c);
}
// Process all channels of a pixel together. The next pixel depends on the
// reconstructed left pixel, but its channels are independent of each other.
template<unsigned N,bool Paeth>
void predict(const std::uint8_t* src,const std::uint8_t* prev,std::uint8_t* dst,std::size_t row){
#if defined(__APPLE__) && defined(CPV_ARM64) && defined(CPV_PIXEL_OPS)
    if(!decode_policy.scalar&&pixel_ops::features().neon){
        // With lo=min(left,up) and hi=max(left,up), Paeth picks hi when
        // 3*corner-left-up <= lo, lo when >= hi, and corner otherwise.
        // Equality must favour a neighbour. Use signed 16-bit lanes.
        auto left=vdup_n_u8(0),corner=left;
        auto load=[](const std::uint8_t* p){
            std::uint64_t word=0;
            std::memcpy(&word,p,N);
            return vreinterpret_u8_u64(vcreate_u64(word));
        };
        for(std::size_t i=0;i<row;i+=N){
            auto up=load(prev+i),diff=load(src+i);
            if constexpr(Paeth){
                auto a=vreinterpretq_s16_u16(vmovl_u8(left));
                auto b=vreinterpretq_s16_u16(vmovl_u8(up));
                auto c=vreinterpretq_s16_u16(vmovl_u8(corner));
                auto lo=vminq_s16(a,b),hi=vmaxq_s16(a,b);
                auto t=vsubq_s16(vsubq_s16(vmulq_n_s16(c,3),b),a);
                auto q=vbslq_s16(vcleq_s16(t,lo),hi,vbslq_s16(vcgeq_s16(t,hi),lo,c));
                left=vadd_u8(diff,vmovn_u16(vreinterpretq_u16_s16(q)));
            }else left=vadd_u8(diff,vhadd_u8(left,up));
            const auto word=vget_lane_u64(vreinterpret_u64_u8(left),0);
            std::memcpy(dst+i,&word,N);
            corner=up;
        }
        return;
    }
#endif
    unsigned left[N]{},corner[N]{};
    for(std::size_t i=0;i<row;i+=N){
        for(unsigned k=0;k<N;++k){
            unsigned up=prev[i+k];
            unsigned prediction=Paeth?paeth(left[k],up,corner[k]):(left[k]+up)/2;
            corner[k]=up;
            left[k]=dst[i+k]=std::uint8_t(src[i+k]+prediction);
        }
    }
}
}
bool has_png_signature(View b) noexcept{
    constexpr std::array<std::uint8_t,8> sig{137,80,78,71,13,10,26,10};
    return b.size()>=8&&std::equal(sig.begin(),sig.end(),b.begin());
}
unsigned png_header_shift(View b){
    if(b.size()<16||be32(b,12)!=0x43674249u)return 0;
    const auto n=be32(b,8);
    if((n!=0&&n!=4)||b.size()<45+n||be32(b,20+n)!=13||be32(b,24+n)!=0x49484452u||
       image_crc32(b.subspan(12,4+n))!=be32(b,16+n))bad();
    return n+12;
}
unsigned png_display_height(View b){
    if(auto shift=png_header_shift(b))return be32(b,shift+20);
    const unsigned h=be32(b,20);
    if(h<=65536||b.size()<33||be32(b,8)!=13||be32(b,12)!=0x49484452u)return h;
    std::array<std::uint8_t,17> header;
    std::copy_n(b.data()+12,17,header.data());
    std::copy_n(header.data()+4,4,header.data()+8);
    return image_crc32(header)==be32(b,29)?be32(b,16):h;
}
#ifdef CPV_PIXEL_OPS
// PNG cICP specifies full-range RGB. Apply the EOTF before primaries
// conversion and keep alpha linear. Untagged PNG defaults to sRGB.
static bool supportedCicp(View c){
    if(c.size()!=4||c[2]!=0||c[3]!=1||(c[0]!=1&&c[0]!=9&&c[0]!=12))return false;
    switch(c[1]){
    case 1:case 8:case 13:case 14:case 15:case 16:case 18:return true;
    default:return false;
    }
}
bool png_hdr_signature(View b) noexcept{
    if(b.size()<33||!has_png_signature(b))return false;
    if(b[24]==16)return true;
    for(std::size_t p=33;p+12<=b.size()&&p<4194304;){
        auto n=be32(b,p),type=be32(b,p+4);
        if(n>b.size()-p-12||type==0x49444154)return false;
        if(type==0x69434350&&n>2&&n<=(4u<<20))return true;
        if(type==0x63494350)return supportedCicp(b.subspan(p+8,n));
        p+=12ull+n;
    }
    return false;
}
struct PngColor {
    pro::Display display;
    std::unique_ptr<MatrixIcc> profile;
    unsigned primaries=1,transfer=13;
    double range;
    std::vector<double> table;
    std::vector<std::array<double,3>> decoded;
    double curveValue(unsigned c,double v)const{
        const double x=v*4096;
        const auto i=std::min(4095u,unsigned(x));
        const auto& curve=profile->curves[c];
        return std::lerp(curve[i],curve[i+1],x-i);
    }
    PngColor(Image& im,ProfessionalView view,unsigned maximum,View cicp,View iccp,bool gray)
        :display(im,view),range(maximum){
        if(!cicp.empty()){
            primaries=cicp[0];transfer=cicp[1];
        }else if(!iccp.empty()){
            auto i=std::find(iccp.begin(),iccp.end(),0)-iccp.begin();
            if(i>0&&i<=79&&std::size_t(i+2)<iccp.size()&&!iccp[i+1]){
                try{
                    auto bytes=deflate::inflate_zlib_bounded(iccp.subspan(i+2),4u<<20);
                    profile=std::make_unique<MatrixIcc>();
                    read_matrix_icc(*profile,bytes,gray);
                    // Cache exact source codes. Never reduce 16-bit samples to
                    // 8 bits or allocate a large table for a small preview.
                    if(!profile->lut&&im.pixels.size()/4>maximum*2){
                        decoded.resize(maximum+1);
                        for(unsigned i=0;i<=maximum;++i)for(unsigned c=0;c<3;++c)
                            decoded[i][c]=curveValue(c,i/range);
                    }
                    return;
                }catch(const std::runtime_error&){profile.reset();}
            }
        }
        if((transfer==16||transfer==18)&&!view.linear)display.view.shoulder=true;
        if(im.pixels.size()/4>maximum){
            table.resize(maximum+1);
            for(unsigned i=0;i<=maximum;++i)table[i]=linear(i/range);
        }
    }
    double linear(double v)const{
        switch(transfer){
        case 8:return v;
        case 13:return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);
        case 16:{
            double x=std::pow(v,32./2523);
            return 10000*std::pow(std::max(0.,x-3424./4096)/(2413./128-2392./128*x),16384./2610);
        }
        case 18:return v<=.5?v*v/3:(std::exp((v-.55991073)/.17883277)+.28466892)/12;
        default:return v<.081?v/4.5:std::pow((v+.099)/1.099,1/.45);
        }
    }
    void store(std::uint8_t* out,unsigned r,unsigned g,unsigned b,unsigned alpha)const{
        std::array<double,3> rgb{};
        if(profile){
            if(profile->lut)rgb=profile->lookup({r/range,g/range,b/range});
            else{
                const unsigned code[]{r,g,b};
                for(unsigned c=0;c<3;++c){
                    const double t=decoded.empty()?curveValue(c,code[c]/range):decoded[code[c]][c];
                    for(unsigned j=0;j<3;++j)rgb[j]+=profile->columns[c][j]*t;
                }
            }
        }else{
            auto value=[&](unsigned i){return table.empty()?linear(i/range):table[i];};
            double x=value(r),y=value(g),z=value(b);
            rgb={x,y,z};
            if(primaries==9)rgb={1.660491*x-.587641*y-.072850*z,
                -.124550*x+1.132900*y-.008350*z,-.018151*x-.100579*y+1.118730*z};
            if(primaries==12)rgb={1.224940*x-.224940*y,-.042057*x+1.042057*y,
                -.019638*x-.078636*y+1.098274*z};
            if(transfer==16||transfer==18){
                double nits=1;
                if(transfer==18)nits=1000*std::pow(std::max(0.,.2126*rgb[0]+.7152*rgb[1]+.0722*rgb[2]),.2);
                for(auto& v:rgb)v*=nits/(display.view.linear?80.:203.);
            }
        }
        display.store(out,float(rgb[0]),float(rgb[1]),float(rgb[2]),float(alpha/range));
    }
};
#endif
static Image parse_png(View b,bool recover,bool display=false,unsigned edge=0,bool defaultOnly=false,[[maybe_unused]] const ProfessionalView* view=nullptr,const PngRow* sink=nullptr,View frame={},const PngNativeRow* direct=nullptr,bool* opaque=nullptr,bool* sameRow=nullptr,std::vector<std::uint8_t>* workspace=nullptr){
    View cicp,iccp;
    bool large=false;
    if(b.size()>pack::limit||!has_png_signature(b))bad();
    const auto apple=png_header_shift(b);
    if(apple&&(defaultOnly||!frame.empty()))bad();
    std::size_t p=8+apple,w=0,h=0,channels=0,filterBpp=0;
    unsigned depth=0,color=0,maximum=0,interlace=0;
    bool header=false,idat=false,closed=false,end=false,palette=false,transparent=false;
    std::array<unsigned,3> transparent_rgb{};
    std::array<std::array<std::uint8_t,4>,256> entries{};
    std::size_t entryCount=0;
    View earlyAlpha;
    Bytes joined;
    View stream;
    auto word=[](View v,std::size_t i){return (unsigned(v[i])<<8)|v[i+1];};
    while(p<b.size()){
        if(b.size()-p<8){if(recover&&idat)break;bad();}
        std::size_t n=be32(b,p);
        auto t=be32(b,p+4);
        // fdAT carries only animation data. The poster uses the consecutive
        // IDAT chunks and its own checksums, filters and zlib end marker.
        if(defaultOnly && idat && t!=0x49444154u){end=true;break;}
        const bool shortChunk=n+4>b.size()-p-8;
        const bool damaged=shortChunk||image_crc32(b.subspan(p+4,n+4))!=be32(b,p+8+n);
        if(damaged){
            if(!recover)bad();
            if(t==0x49444154u)n=std::min(n,b.size()-p-8);
            else if(!header&&t==0x49484452u&&n==13&&!shortChunk&&!apple&&png_display_height(b)!=be32(b,20)){
                // The corrected height is used below, without modifying the source.
            }else{
                if(idat)break;
                if(!header||!(b[p+4]&32)||t==0x6163544cu||t==0x74524e53u)bad();
                // A bad text/time checksum must not skip PLTE, tRNS, colour
                // or animation chunks. Try the exact following boundary
                // first, including for text larger than the resync window.
                if(!shortChunk&&(t==0x74455874u||t==0x69545874u||t==0x7a545874u||t==0x74494d45u)){
                    const auto next=p+n+12;
                    if(b.size()-next>=12&&be32(b,next)<=b.size()-next-12){
                        p=next;
                        continue;
                    }
                }
                // Resynchronize across damaged ancillary data only. Do not
                // cross an image boundary or accept an unchecked candidate.
                const auto stop=std::min(b.size(),p+65536);
                for(p+=8;p+12<=stop;++p){
                    auto tag=be32(b,p+4);
                    if(tag==0x49484452u||tag==0x49454e44u||tag==0x6163544cu)bad();
                    if(tag==0x49444154u)break;
                }
                if(p+12>stop)bad();
                const auto length=be32(b,p);
                if(length>b.size()-p-12||image_crc32(b.subspan(p+4,length+4))!=be32(b,p+8+length))bad();
                continue;
            }
        }
        auto payload=b.subspan(p+8,n);
        for(unsigned j=0;j<4;++j){auto c=b[p+4+j];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')))bad();}
        if(b[p+6]&32)bad();
        if(!header&&t!=0x49484452u)bad();
        if(idat&&t!=0x49444154u)closed=true;
        switch(t){
        case 0x49484452u:{
            if(header||n!=13)bad();
            w=be32(payload,0);h=recover?png_display_height(b):be32(payload,4);depth=payload[8];color=payload[9];
            interlace=payload[12];
            if(!w||!h||payload[10]||payload[11]||interlace>1)bad();
            if(apple&&(depth!=8||interlace||(color!=2&&color!=6)))bad();
            switch(color){
            case 0:channels=1;if(depth!=1&&depth!=2&&depth!=4&&depth!=8&&depth!=16)bad();break;
            case 2:channels=3;if(depth!=8&&depth!=16)bad();break;
            case 3:channels=1;if(depth!=1&&depth!=2&&depth!=4&&depth!=8)bad();break;
            case 4:channels=2;if(depth!=8&&depth!=16)bad();break;
            case 6:channels=4;if(depth!=8&&depth!=16)bad();break;
            default:bad();
            }
            maximum=(1u<<depth)-1;
            // x64 size_t; PNG dimensions are bounded before products.
            // The higher pixel limit is available only to bounded row sinks
            // or reductions. It never enables a full-size BGRA allocation.
            const bool bounded=display&&!interlace&&!recover&&(edge||sink);
            if(h>(bounded?(128ull<<20):pack::limit)/w)bad();
            large=w*h>pack::limit/4;
            if(large&&(!display||interlace||recover||w>65536||h>65536))bad();
            filterBpp=(channels*depth+7)/8;
            header=true;break;}
        case 0x63494350u:
#ifdef CPV_PIXEL_OPS
            if(!idat&&supportedCicp(payload))cicp=payload;
#endif
            break;
        case 0x69434350u:
            if(!idat&&n<=(4u<<20))iccp=payload;
            break;
        case 0x504c5445u:
            if(palette||idat||(transparent&&earlyAlpha.empty()&&!(recover&&color==2))||color==0||color==4||!n||n>768||n%3)bad();
            entryCount=n/3;
            if(color==3&&entryCount>std::size_t(maximum)+1)bad();
            for(std::size_t i=0;i<entryCount;++i)entries[i]={payload[3*i+2],payload[3*i+1],payload[3*i],255};
            if(earlyAlpha.size()>entryCount)bad();
            for(std::size_t i=0;i<earlyAlpha.size();++i)entries[i][3]=earlyAlpha[i];
            palette=true;break;
        case 0x74524e53u:
            if(transparent||idat)bad();
            if(color==0||color==2){
                const unsigned count=color==0?1:3;
                if(n!=2*count)bad();
                for(unsigned i=0;i<count;++i){transparent_rgb[i]=word(payload,2*i);if(transparent_rgb[i]>maximum){
                    if(recover&&color==0&&depth<8&&transparent_rgb[i]==255)transparent_rgb[i]=maximum;
                    else bad();
                }}
            }else if(color==3){
                if(recover&&!palette&&n&&n<=256){earlyAlpha=payload;transparent=true;break;}
                if(!palette||!n||n>entryCount)bad();
                for(std::size_t i=0;i<n;++i)entries[i][3]=payload[i];
            }else bad();
            transparent=true;break;
        case 0x49444154u:
            if(closed||(color==3&&!palette)||n>pack::limit-stream.size())bad();
            // The common single-IDAT stream is already contiguous and
            // lives until the last scanline. Join only split streams.
            if(!frame.empty()){
                if(idat||n)bad();
                stream=frame;
            }else if(stream.empty())stream=payload;
            else if(!payload.empty()){
                if(joined.empty())joined.assign(stream.begin(),stream.end());
                joined.insert(joined.end(),payload.begin(),payload.end());
                stream=joined;
            }
            idat=true;break;
        case 0x49454e44u:
            if(n||!idat||(!recover&&p+12!=b.size()))bad();end=true;break;
        case 0x6163544cu:case 0x6663544cu:case 0x66644154u:if(!defaultOnly)bad();break;
        default:if(!(b[p+4]&32))bad();break;
        }
        if(end||(damaged&&idat))break;
        p+=n+12;
    }
    if(!header||!idat||(!end&&!recover))bad();
    struct Pass{std::size_t x,y,dx,dy,w=0,h=0,row=0;};
    std::array<Pass,7> passes{{{0,0,8,8},{4,0,8,8},{0,4,4,8},{2,0,4,4},{0,2,2,4},{1,0,2,2},{0,1,1,2}}};
    const unsigned passCount=interlace?7:1;
    if(!interlace)passes[0]={0,0,1,1};
    std::size_t expected=0;
    for(unsigned i=0;i<passCount;++i){
        auto& pass=passes[i];
        if(w<=pass.x||h<=pass.y)continue;
        pass.w=(w-pass.x+pass.dx-1)/pass.dx;
        pass.h=(h-pass.y+pass.dy-1)/pass.dy;
        pass.row=(pass.w*channels*depth+7)/8;
        const std::size_t budget=display&&!interlace&&!recover?
            (edge||sink?513u:257u)*1024*1024:pack::limit;
        if(pass.row>=budget||pass.h>(budget-expected)/(pass.row+1))bad();
        expected+=pass.h*(pass.row+1);
    }
    if(sink&&interlace)bad();
    // On Apple silicon strict still-image decoding can use the same
    // bounded scanline producer as the viewer. The worker sees complete
    // rows in order and finishes before any pixels escape.
    bool pipeline=false;
#if defined(__APPLE__) && defined(CPV_ARM64) && defined(CPV_PIXEL_OPS)
    pipeline=!apple&&!sink&&!edge&&!interlace&&!recover&&depth==8&&
        (color==2||color==6)&&expected>=(8u<<20)&&passes[0].row<65536;
#endif
    const bool streaming=(apple&&!recover)||sink||large||expected>pack::limit||pipeline||
        ((display||!frame.empty())&&!recover&&!interlace&&expected>=256*1024&&passes[0].row<1024*1024);
    Bytes filtered;
    if(!streaming){
        // CgBI has raw DEFLATE and premultiplied BGR(A). Keep its original
        // filter history and discard any unfinished scanline before conversion.
        if(recover)filtered=apple?deflate::inflate_raw_prefix(stream,expected):
                                  deflate::inflate_zlib_prefix(stream,expected);
        else filtered=deflate::inflate_zlib(stream,expected);
        if(recover){
            std::size_t valid=0;
            bool stopped=false;
            for(auto& pass:passes){
                const auto stride=pass.row+1;
                std::size_t rows=0;
                while(!stopped&&rows<pass.h&&stride<=filtered.size()-valid&&filtered[valid]<=4){
                    valid+=stride;++rows;
                }
                if(rows<pass.h)stopped=true;
                pass.h=rows;
            }
            if(!valid)bad();
            if(!interlace)h=passes[0].h;
            filtered.resize(valid);
        }
        Bytes().swap(joined);
    }
    if(edge&&(!streaming||edge>(w*h>pack::limit?4096u:1024u)))bad();
    const auto maxAxis=std::max(w,h);
    auto scaleAxis=[&](std::size_t n){return unsigned(edge?std::max<std::size_t>(1,(n*edge+maxAxis/2)/maxAxis):n);};
    Image image{scaleAxis(w),scaleAxis(h),{}};
    if(!sink||edge)image.pixels.resize(std::size_t(image.width)*image.height*4);
    // An intact RGB or grayscale PNG without a transparency key writes
    // alpha 255 throughout. Only expose this hint after a successful parse.
    if(opaque)*opaque=!transparent&&(color==0||color==2);
    bool wide=false;
#ifdef CPV_PIXEL_OPS
    std::unique_ptr<PngColor> converter;
    wide=view||!cicp.empty()||!iccp.empty();
    if(wide)converter=std::make_unique<PngColor>(image,view?*view:ProfessionalView{},color==3?255u:maximum,cicp,iccp,color==0||color==4);
#endif
    std::size_t offset=0;
    auto scale=[&](unsigned v){return static_cast<std::uint8_t>((v*255u+maximum/2)/maximum);};
    for(unsigned i=0;i<passCount;++i){
      const auto& pass=passes[i];
      if(!pass.w||!pass.h)continue;
      const auto row=pass.row;
      const bool native=direct&&!apple&&depth==8&&!wide&&!transparent&&(color==2||color==6);
      Bytes prev(row),current(row),line(edge||(sink&&!native)?w*4:0);
      // For the shell, average complete source cells with alpha weighting.
      // Only one row of output sums is live, even for a very tall diagram.
      using Cell=std::array<std::uint64_t,5>;
      std::vector<Cell> sums(edge?image.width:0);
      std::vector<std::size_t> ends(sums.size());
      for(unsigned x=0;x<ends.size();++x)ends[x]=((x+1)*w+image.width/2)/image.width;
      std::size_t y=0,dy=0;
      // Reuse the inflater's byte comparison (including the filter).
      // Only None/Sub are independent of the pixels on the previous row.
      bool repeated=false;
      const bool frameRows=!frame.empty()&&!native&&color==6;
      // The Apple consumer now proves equality across slab boundaries.
      // Only complete, byte-identical independent rows bypass unfiltering.
      const bool directRows=native||pipeline;
      const bool reuseRow=streaming&&(frameRows||directRows)&&!recover&&!edge&&!wide&&!interlace&&
                          depth==8&&row>=512&&row<32768&&!decode_policy.scalar;
#if defined(CPV_PIXEL_OPS) && defined(CPV_ARM64)
      bool previousInImage=false;
#endif
      auto consume=[&](View bytes){
        const auto f=bytes[0];if(f>4)bad();
        // A zero Up delta also proves equality. The previous samples stay
        // in place even across a run of Up rows followed by a Paeth row.
        static constexpr std::uint8_t zero[32768]{};
        const bool copy=(repeated&&f<=1)||(reuseRow&&f==2&&y&&bytes[1]==0&&
                                            !std::memcmp(bytes.data()+1,zero,row));
        if(sameRow)*sameRow=copy;
        if(copy){
            if(native)(*direct)(prev,channels);
            else if(sink)(*sink)(line);
            else{
                const size_t stride=4ull*w;
                auto dst=image.pixels.data()+stride*y;
                std::memcpy(dst,dst-stride,stride);
            }
            ++y;return;
        }
#if defined(CPV_PIXEL_OPS) && defined(CPV_ARM64)
        // A filter-free RGBA row already has the final samples. Retain
        // the BGRA result as predictor history, just like Sub below.
        if(f==0&&!apple&&!edge&&!native&&!wide&&!interlace&&depth==8&&color==6&&
           !decode_policy.scalar&&pixel_ops::features().neon){
            pixel_ops::convert(bytes.data()+1,sink?line.data():image.pixels.data()+row*y,w,pixel_ops::Op::swap_rb);
            if(sink)(*sink)(line);
            previousInImage=true;
            ++y;return;
        }
        // Consecutive Sub rows only need the left pixel. Recover RGBA from
        // the stored BGRA row just once when a vertical filter follows.
        if(previousInImage&&f>=2)
            pixel_ops::convert(sink?line.data():image.pixels.data()+row*(y-1),prev.data(),w,pixel_ops::Op::swap_rb);
        previousInImage=false;
#endif
        if(f==0)std::copy_n(bytes.data()+1,row,current.data());
        else if(f==2){
            for(std::size_t x=0;x<row;++x)current[x]=std::uint8_t(bytes[x+1]+prev[x]);
        }else if(f==1){
#ifdef CPV_PIXEL_OPS
#ifdef CPV_ARM64
            if(!apple&&!edge&&!native&&!interlace&&!wide&&!transparent&&depth==8&&
               (color==2||color==6)&&pixel_ops::features().neon){
                auto dst=sink?line.data():image.pixels.data()+4*w*y;
                // The sink borrows an owned line. It is still available
                // if the next filter needs the preceding RGBA samples.
                previousInImage=color==6;
                pixel_ops::png_sub_bgra(bytes.data()+1,previousInImage?nullptr:current.data(),dst,row,unsigned(filterBpp));
                if(sink)(*sink)(line);
                ++y;prev.swap(current);return;
            }else
#endif
            pixel_ops::sub_filter(bytes.data()+1,current.data(),row,unsigned(filterBpp));
#else
            std::copy_n(bytes.data()+1,filterBpp,current.data());
            for(auto x=filterBpp;x<row;++x)current[x]=std::uint8_t(bytes[x+1]+current[x-filterBpp]);
#endif
        }else if(filterBpp==6||filterBpp==8){
            auto fn=filterBpp==6?(f==4?predict<6,true>:predict<6,false>):
                                 (f==4?predict<8,true>:predict<8,false>);
            fn(bytes.data()+1,prev.data(),current.data(),row);
        }else if(filterBpp==3||filterBpp==4){
            auto fn=filterBpp==3?(f==4?predict<3,true>:predict<3,false>):
                                 (f==4?predict<4,true>:predict<4,false>);
            fn(bytes.data()+1,prev.data(),current.data(),row);
        }else for(std::size_t x=0;x<row;++x){
            const unsigned a=x>=filterBpp?current[x-filterBpp]:0,bv=prev[x],c=x>=filterBpp?prev[x-filterBpp]:0;
            unsigned predictor=0;
            switch(f){case 1:predictor=a;break;case 3:predictor=(a+bv)/2;break;case 4:predictor=paeth(a,bv,c);break;default:break;}
            current[x]=static_cast<std::uint8_t>(unsigned(bytes[1+x])+predictor);
        }
        if(native){
            (*direct)(current,channels);
            ++y;
            prev.swap(current);
            return;
        }
        auto sampleAt=[&](std::size_t i)->unsigned{
            if(depth==8)return current[i];
            if(depth==16)return word(current,i*2);
            const auto bit=i*depth;
            return (unsigned(current[bit/8])>>(8-depth-bit%8))&maximum;
        };

        if(apple){
            // Filter history stays in associated BGR(A). Only convert the
            // output to straight BGRA, before colour management and resize.
            auto* dst=edge||sink?line.data():image.pixels.data()+4*y*w;
            for(std::size_t x=0;x<w;++x,dst+=4){
                const auto* src=current.data()+channels*x;
                const unsigned a=color==6?src[3]:255;
                for(unsigned c=0;c<3;++c){
                    if(src[c]>a)bad();
                    dst[c]=std::uint8_t(a?(src[c]*255u+a/2)/a:0);
                }
                dst[3]=std::uint8_t(color==2&&transparent&&src[2]==transparent_rgb[0]&&
                                    src[1]==transparent_rgb[1]&&src[0]==transparent_rgb[2]?0:a);
#ifdef CPV_PIXEL_OPS
                if(wide)converter->store(dst,dst[2],dst[1],dst[0],dst[3]);
#endif
            }
        }else if(interlace&&!recover&&!wide&&!transparent&&depth==8&&(color==6||color==2)){
            // Adam7 pass rows need only a scatter and component permutation.
            auto base=image.pixels.data()+4*((pass.y+y*pass.dy)*w+pass.x);
            for(std::size_t x=0;x<pass.w;++x){
                const auto src=current.data()+x*channels;
                auto dst=base+4*x*pass.dx;
                dst[0]=src[2];dst[1]=src[1];dst[2]=src[0];dst[3]=color==6?src[3]:255;
            }
        }else if(color==6&&depth==8&&!wide&&!interlace){
            auto dst=edge||sink?line.data():image.pixels.data()+row*y;
#ifdef CPV_PIXEL_OPS
            pixel_ops::convert(current.data(),dst,w,pixel_ops::Op::swap_rb);
#else
            for(std::size_t k=0;k<row;k+=4){
                dst[k]=current[k+2];dst[k+1]=current[k+1];
                dst[k+2]=current[k];dst[k+3]=current[k+3];
            }
#endif
        }else if(color==2&&depth==8&&!wide&&!interlace&&!transparent){
            auto dst=edge||sink?line.data():image.pixels.data()+w*4*y;
#ifdef CPV_PIXEL_OPS
            pixel_ops::expand24(current.data(),dst,w,true);
#else
            for(std::size_t k=0;k<w;++k){
                dst[k*4]=current[k*3+2];dst[k*4+1]=current[k*3+1];
                dst[k*4+2]=current[k*3];dst[k*4+3]=255;
            }
#endif
#ifdef CPV_PIXEL_OPS
        }else if(color==0&&depth==1&&!wide&&!interlace&&!transparent){
            auto dst=edge||sink?line.data():image.pixels.data()+w*4*y;
            pixel_ops::expand_mono(current.data(),dst,w);
#endif
        }else for(std::size_t x=0;x<pass.w;++x){
            const auto s=x*channels,d=4*(edge||sink?x:((pass.y+y*pass.dy)*w+pass.x+x*pass.dx));
            auto* out=(edge||sink?line.data():image.pixels.data())+d;
            if(color==3){
                const auto index=sampleAt(s);
                if(index>=entryCount){
                    // Only earlier, fully unfiltered rows can be trusted.
                    // Exclude the entire offending row, even its valid prefix.
                    if(!recover||interlace||!y||edge||sink||streaming)bad();
                    image.height=unsigned(y);image.pixels.resize(y*w*4);
                    return;
                }
                std::copy(entries[index].begin(),entries[index].end(),out);
#ifdef CPV_PIXEL_OPS
                if(wide)converter->store(out,out[2],out[1],out[0],out[3]);
#endif
            }else if(color==0||color==4){
                const unsigned g=sampleAt(s);
                out[0]=out[1]=out[2]=scale(g);
                out[3]=color==4?scale(sampleAt(s+1)):static_cast<std::uint8_t>(transparent&&g==transparent_rgb[0]?0:255);
#ifdef CPV_PIXEL_OPS
                if(wide)converter->store(out,g,g,g,color==4?sampleAt(s+1):(out[3]?maximum:0));
#endif
            }else{
                const unsigned r=sampleAt(s),g=sampleAt(s+1),bl=sampleAt(s+2);
                out[0]=scale(bl);out[1]=scale(g);out[2]=scale(r);
                out[3]=color==6?scale(sampleAt(s+3)):static_cast<std::uint8_t>(transparent&&r==transparent_rgb[0]&&g==transparent_rgb[1]&&bl==transparent_rgb[2]?0:255);
#ifdef CPV_PIXEL_OPS
                if(wide)converter->store(out,r,g,bl,color==6?sampleAt(s+3):(out[3]?maximum:0));
#endif
            }
            if(recover&&interlace){
                // Adam7 progressive display: each new sample refines a cell.
                auto left=pass.x+x*pass.dx,top=pass.y+y*pass.dy;
                for(auto v=top;v<std::min(h,top+pass.dy-pass.y);++v)
                    for(auto u=left;u<std::min(w,left+pass.dx-pass.x);++u)
                        if(u!=left||v!=top)std::copy_n(out,4,image.pixels.data()+4*(v*w+u));
            }
        }
        if(sink)(*sink)(line);
        if(edge){
            const bool finish=y+1==((dy+1)*h+image.height/2)/image.height;
            std::size_t x=0;
            for(unsigned dx=0;dx<image.width;++dx){
                auto& sum=sums[dx];
                const auto right=ends[dx];
                for(;x<right;++x){
                    const auto p=line.data()+4*x;
                    for(unsigned c=0;c<3;++c)sum[c]+=p[c]*p[3];
                    sum[3]+=p[3];++sum[4];
                }
                if(finish){
                    auto p=image.pixels.data()+(dy*image.width+dx)*4;
                    if(sum[3])for(unsigned c=0;c<3;++c)p[c]=std::uint8_t((sum[c]+sum[3]/2)/sum[3]);
                    p[3]=std::uint8_t((sum[3]+sum[4]/2)/sum[4]);
                    sum={};
                }
            }
            if(finish)++dy;
        }
        ++y;
        prev.swap(current);
      };
      if(streaming)deflate::inflate_zlib_rows(stream,row+1,pass.h,consume,native||pipeline,reuseRow?&repeated:nullptr,workspace,apple!=0);
      else while(y<pass.h){
          consume(View(filtered).subspan(offset,row+1));
          if(!interlace&&recover&&image.height!=h)return image;
          offset+=row+1;
      }
    }
    if(offset!=filtered.size())bad();
    return image;
}
#ifdef CPV_PIXEL_OPS
Image decode_png_hdr(View b,const ProfessionalView& view){
    if(!png_hdr_signature(b)||view.layer)bad();
    return parse_png(b,false,true,0,false,&view);
}
#endif
Image decode_png_frame(View envelope,View stream,const PngRow* rows,bool* sameRow,std::vector<std::uint8_t>* workspace){
    if(stream.empty()||envelope.size()>pack::limit||stream.size()>pack::limit-envelope.size())bad();
    return parse_png(envelope,false,false,0,false,nullptr,rows,stream,nullptr,nullptr,sameRow,workspace);
}
Image decode_apng_default(View b,const PngRow* sink,bool* sameRow){
    return parse_png(b,false,true,0,true,nullptr,sink,{},nullptr,nullptr,sameRow);
}
Image decode_png(View b){return parse_png(b,false);}
void png_rows(View b,const PngRow& consume){
    if(!consume)bad();
    parse_png(b,false,true,0,false,nullptr,&consume);
}
void png_thumbnail_rows(View b,const PngNativeRow& consume){
    if(!consume)bad();
    PngRow fallback=[&](View row){consume(row,0);};
    parse_png(b,false,true,0,false,nullptr,&fallback,{},&consume);
}
Image decode_png_reduced(View b,unsigned edge){
    if(!edge)bad();
    return parse_png(b,false,true,edge);
}
// Some carved resource strips are followed by a 1CD chain of 256-byte
// records. Only expose an embedded strip as such, never as decoded rows
// of the damaged image. Require matching layout, a stored ZIP member,
// its CRC, and strict validation of the entire nested PNG.
static Image embedded_strip(View b){
    if(b.size()<1024||!has_png_signature(b)||be32(b,8)!=13||be32(b,12)!=0x49484452||
       image_crc32(b.subspan(12,17))!=be32(b,29)||be32(b,37)!=0x49444154)bad();
    auto w=be32(b,16),h=be32(b,20);
    if(!h||h>256||w>16384||w/h<4||w%h||b[24]!=8||b[25]!=6)bad();
    auto le16=[&](std::size_t i){return b[i]+256u*b[i+1];};
    auto le32=[&](std::size_t i){return le16(i)+(le16(i+2)<<16);};
    auto record=[&](std::size_t p){return le16(p+4)==250&&le32(p)>1;};
    auto stop=std::min<std::size_t>(b.size(),1024*1024);
    for(std::size_t first=41;first<256;++first){
        if(!record(first)||!record(first+256)||!record(first+512))continue;
        auto base=le32(first)-1;
        if(base>0xffffff||le32(first+256)!=base+2||le32(first+512)!=base+3)continue;
        for(auto p=first;p+256<=stop;p+=256){
            auto z=p+6;
            if(!record(p)||le32(z)!=0x04034b50||le32(z+6)||le16(z+28))continue;
            auto n=le32(z+18),name=le16(z+26);
            if(n<57||n>256*1024||n!=le32(z+22)||name<5||name>100||
               be32(b,z+26+name)!=0x2e706e67)continue;
            auto start=z+30+name;
            if(!has_png_signature(b.subspan(start))||be32(b,start+20)>256||
               !be32(b,start+20)||be32(b,start+16)>16384||
               be32(b,start+16)*h!=be32(b,start+20)*w||
               !std::equal(b.begin()+24,b.begin()+29,b.begin()+start+24))continue;
            Bytes file;file.reserve(n);
            auto pos=p;
            for(;;){
                const auto amount=std::min(n-file.size(),pos+256-start);
                file.insert(file.end(),b.data()+start,b.data()+start+amount);
                if(file.size()==n)break;
                const auto next=le32(pos);
                if(next<base||next-base>(stop-first-256)/256)bad();
                pos=first+256*(next-base);
                if(!record(pos))bad();
                start=pos+6;
            }
            if(image_crc32(file)!=le32(z+14))bad();
            return decode_png(file);
        }
        break;
    }
    bad();
}
#include "png_detail.inc"
PngDisplay decode_png_for_display(View b){
    if(panorama_png(b)){
        bool opaque=false;
        auto overview=parse_png(b,false,true,4096,false,nullptr,nullptr,{},nullptr,&opaque);
        return {std::move(overview),false,false,opaque};
    }
    try{
        bool opaque=false;
        auto image=parse_png(b,false,true,0,false,nullptr,nullptr,{},nullptr,&opaque);
        return {std::move(image),false,false,opaque};
    }
    catch(const std::runtime_error&){
        try{return {parse_png(b,true),true};}
        catch(const std::runtime_error&){return {embedded_strip(b),true,true};}
    }
}
}
