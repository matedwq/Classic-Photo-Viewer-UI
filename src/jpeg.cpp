#include "chroma_pair.hpp"
#include "jpeg.hpp"
#include "photo_detail.hpp"
#include <cstring>
#include <bit>
#ifdef CPV_PIXEL_OPS
#include "heif_icc.hpp"
#endif
#include "raw_parallel.hpp"
#include "raw_jpeg.hpp"
#include "jpeg_idct.hpp"
#include "jpeg_color.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <memory>
#include <stdexcept>
#include <cstddef>

namespace cpv {
unsigned jpeg_scan_lines(std::span<const std::uint8_t> bytes) noexcept{
    // T.81 B.2.5. Never search APP data, stuffed literals or a later scan.
    std::size_t p=0;
    bool scan=false;
    for(unsigned headers=0;p<bytes.size();){
        if(scan){
            auto it=std::find(bytes.begin()+p,bytes.end(),255);
            if(it==bytes.end())return 0;
            p=std::size_t(it-bytes.begin());
        }
        if(bytes[p]!=255)return 0;
        while(p<bytes.size()&&bytes[p]==255)++p;
        if(p==bytes.size())return 0;
        const auto marker=bytes[p++];
        if(scan&&(!marker||(marker>=0xd0&&marker<=0xd7)))continue;
        if(bytes.size()-p<2)return 0;
        const unsigned n=256u*bytes[p]+bytes[p+1];
        if(n<2||n>bytes.size()-p)return 0;
        if(scan)return marker==0xdc&&n==4?256u*bytes[p+2]+bytes[p+3]:0;
        if(++headers>4096)return 0;
        if(marker==0xda)scan=true;
        else if(marker!=0xc4&&marker!=0xdb&&marker!=0xdd&&marker!=0xfe&&
                (marker<0xe0||marker>0xef))return 0;
        p+=n;
    }
    return 0;
}
std::span<const std::uint8_t> jpeg_standard_tables() noexcept {
            static constexpr std::uint8_t defaults[]={
                0x00,0x00,0x01,0x05,0x01,0x01,0x01,0x01,0x01,0x01,0x00,0x00,0x00,0x00,0x00,0x00,
                0x00,0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x10,0x00,0x02,
                0x01,0x03,0x03,0x02,0x04,0x03,0x05,0x05,0x04,0x04,0x00,0x00,0x01,0x7d,0x01,0x02,
                0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,0x22,0x71,
                0x14,0x32,0x81,0x91,0xa1,0x08,0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,0x24,0x33,
                0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,0x29,0x2a,
                0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,
                0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,
                0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x8a,0x92,
                0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,
                0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,
                0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,0xe3,0xe4,
                0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa,
                0x01,0x00,0x03,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x01,0x00,0x00,0x00,0x00,
                0x00,0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x11,0x00,0x02,
                0x01,0x02,0x04,0x04,0x03,0x04,0x07,0x05,0x04,0x04,0x00,0x01,0x02,0x77,0x00,0x01,
                0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,0x13,0x22,
                0x32,0x81,0x08,0x14,0x42,0x91,0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,0x15,0x62,
                0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,0x27,0x28,
                0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,
                0x53,0x54,0x55,0x56,0x57,0x58,0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,
                0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
                0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,
                0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,
                0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe2,0xe3,
                0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa
            };
    return defaults;
}

namespace {
using Byte=std::uint8_t;
using View=std::span<const Byte>;
constexpr std::size_t budget=256u*1024u*1024u;
[[noreturn]] void fail(const char* why){throw std::runtime_error(why);}
constexpr std::array<unsigned,64> zigzag={
    0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,
    12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
    58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
struct Cursor {
    View data;
    std::size_t p=0;
    unsigned byte(){if(p>=data.size())fail("JPEG truncated");return data[p++];}
    unsigned word(){const auto hi=byte();return (hi<<8)|byte();}
    unsigned marker(){
        if(byte()!=255)fail("JPEG expected marker");
        unsigned m;do{m=byte();}while(m==255);
        if(!m)fail("JPEG invalid marker");return m;
    }
    View segment(){
        const auto n=word();
        if(n<2||n-2>data.size()-p)fail("JPEG segment length");
        auto result=data.subspan(p,n-2);p+=n-2;return result;
    }
    bool done() const{return p==data.size();}
    bool missingMarker() const{return done()||(data.size()-p==1&&data[p]==255);}
    bool interruptedSegment() const{
        const auto left=data.size()-p;
        return left<2||std::size_t(data[p]*256+data[p+1])>left;
    }
};
// Damage inside an entropy-coded scan is distinct from invalid headers,
// allocation limits, unsupported modes and invalid coefficient ranges.
struct ScanDamage:std::runtime_error {using std::runtime_error::runtime_error;};
struct Bits {
    Cursor& c;
    unsigned value=0,left=0;
    unsigned bit(){
        if(!left){
            if(c.done())throw ScanDamage("JPEG truncated");
            value=c.byte();
            if(value==255&&(c.done()||c.byte()!=0))throw ScanDamage("JPEG unexpected entropy marker");
            left=8;
        }
        return (value>>--left)&1u;
    }
    unsigned get(unsigned n){
        if(n<=left){left-=n;return (value>>left)&((1u<<n)-1);}
        // Consume an ordinary entropy byte in one step. Stuffing, restart
        // markers and short buffers keep the checked bit reader below.
        if(n<=left+8 && !c.done() && c.data[c.p]!=255){
            unsigned word=(value<<8)|c.data[c.p++];
            left+=8-n;
            value=word&255;
            return (word>>left)&((1u<<n)-1);
        }
        unsigned v=0;while(n--)v=(v<<1)|bit();return v;
    }
    int receive(unsigned n){
        if(!n)return 0;
        auto v=get(n);
        return v<(1u<<(n-1))?int(v)-int((1u<<n)-1):int(v);
    }
    void align(bool allowZeroFill=false){
        const auto mask=(1u<<left)-1;
        const auto padding=value&mask;
        if(padding!=mask&&!(allowZeroFill&&padding==0))fail("JPEG entropy padding");
        left=0;
    }
};
struct Huffman {
    std::array<unsigned,17> first{},count{},offset{};
    std::array<Byte,256> symbols{};
    std::array<std::uint16_t,256> lookup{};
    struct AcCode {std::uint8_t bits,run;std::int16_t value;};
    std::vector<AcCode> fast;
#ifndef CPV_JPEG_FORCE_SCALAR
    // A 1x1 inverse transform depends only on DC. For a 12-bit prefix,
    // store the bit length, number of AC positions and end-of-block flag.
    // The final magnitude may extend past the prefix, but never past the
    // checked reservoir. Ordinary IDCTs keep their coefficient table.
    std::vector<std::uint16_t> spans;
    void prepareSpans(){
        spans.assign(4096,0);
        for(unsigned n=1;n<=12;++n)for(unsigned j=0;j<count[n];++j){
            const auto symbol=symbols[offset[n]+j];
            unsigned size=symbol&15;
            if(size>10||(!size&&symbol&&symbol!=240))continue;
            auto value=symbol?((1+(symbol>>4))<<5):0x8000u;
            const auto base=(first[n]+j)<<(12-n);
            std::fill_n(spans.begin()+base,1u<<(12-n),std::uint16_t(value+n+size));
        }
        // Compose only complete codes from the original prefix. A zero
        // entry leaves the next code to the bounded Huffman reader.
        for(unsigned i=0;i<4096;++i){
            unsigned hit=spans[i];
            if(!hit||(hit&0x8000))continue;
            unsigned used=hit&31;
            while(used<12){
                auto next=spans[(i<<used)&4095];
                if(!next||used+(next&31)>12)break;
                hit+=next;
                if(next&0x8000)break;
                used=hit&31;
            }
            spans[i]=std::uint16_t(hit);
        }
    }
    // On an eighth-scale sequential decode the AC magnitudes have no
    // effect on the pixel. Reuse the unstuffed DC prefix for the first
    // runs instead of advancing and rebuilding the bit window twice.
    bool thumbnailBlock(Bits& b,const Huffman& dc,int& predictor)const{
        unsigned k=1;
        if(!dc.fast.empty()&&b.c.data.size()-b.c.p>=8){
            auto src=b.c.data.data()+b.c.p;
            std::uint64_t word;
            std::memcpy(&word,src,8);
            if(!((~word-0x0101010101010101ull)&word&0x8080808080808080ull)){
                auto bits=(std::uint64_t(b.value)<<56)|(std::byteswap(word)>>8);
                unsigned left=56+b.left;
                auto hit=dc.fast[(bits>>(left-10))&1023];
                if(hit.bits){
                    predictor+=hit.value;
                    if(predictor< -2048||predictor>=2048)throw ScanDamage("JPEG DC predictor range");
                    left-=hit.bits;
                    bool eob=prefix(bits,left,k);
                    unsigned used=7-left/8;
                    if(used){b.c.p+=used;b.value=src[used-1];}
                    b.left=left&7;
                    if(!eob)consumeAc(b,k);
                    return eob&&k==1;
                }
            }
        }
        bool eob;
        predictor+=dc.difference(b,8,*this,eob);
        if(predictor< -2048||predictor>=2048)throw ScanDamage("JPEG DC predictor range");
        if(!eob)consumeAc(b,k);
        return eob;
    }
    bool prefix(std::uint64_t bits,unsigned& left,unsigned& k)const{
        do{
            unsigned hit=spans[(bits>>(left-12))&4095];
            const auto next=k+((hit&0x7fff)>>5);
            // A dense block can finish without EOB. Leave its last
            // code to the checked reader to avoid eating the next DC.
            if(!hit||(hit&31)>left||next>=64)break;
            left-=hit&31;k=next;
            if(hit&0x8000)return true;
        }while(left>=12);
        return false;
    }
    void consumeAc(Bits& b,unsigned k)const{
        while(k<64){
            if(b.c.data.size()-b.c.p>=8){
                auto* src=b.c.data.data()+b.c.p;
                std::uint64_t word;
                std::memcpy(&word,src,8);
                if(!((~word-0x0101010101010101ull)&word&0x8080808080808080ull)){
                    const auto bits=(std::uint64_t(b.value)<<56)|(std::byteswap(word)>>8);
                    unsigned left=56+b.left;
                    bool end=prefix(bits,left,k);
                    const auto used=7-left/8;
                    if(used){b.c.p+=used;b.value=src[used-1];}
                    b.left=left&7;
                    if(end)return;
                    if(left<22)continue;
                }
            }
            const unsigned symbol=decode(b);
            if(!symbol)return;
            const unsigned size=symbol&15;
            if((!size&&symbol!=240)||size>10)throw ScanDamage("JPEG invalid AC size");
            k+=1+(symbol>>4);
            if(k>64)throw ScanDamage("JPEG invalid AC run");
            if(size)b.get(size);
        }
    }
#endif
    bool ready=false;
    void read(Cursor& c){
        unsigned total=0,code=0;
        for(unsigned n=1;n<=16;++n){count[n]=c.byte();total+=count[n];}
        if(!total||total>256)fail("JPEG Huffman size");
        unsigned index=0;
        for(unsigned n=1;n<=16;++n){
            code<<=1;first[n]=code;offset[n]=index;
            // JPEG reserves the all-ones code for entropy padding.
            if(code+count[n]>=(1u<<n)&&count[n])fail("JPEG invalid Huffman tree");
            code+=count[n];index+=count[n];
        }
        for(unsigned i=0;i<total;++i)symbols[i]=static_cast<Byte>(c.byte());
        lookup.fill(0);
        for(unsigned n=1;n<=8;++n)for(unsigned j=0;j<count[n];++j){
            const auto entry=std::uint16_t((symbols[offset[n]+j]<<4)|n);
            std::fill_n(lookup.begin()+((first[n]+j)<<(8-n)),1u<<(8-n),entry);
        }
        ready=true;
    }
    // Sequential JPEG often spends more time reading small DC changes
    // than predicting them. Include their signed amplitude in a 4 KiB
    // table. A zero bit count always means "use the checked reader".
    void prepareDc(){
        fast.assign(1024,AcCode{});
        for(unsigned n=1;n<=10;++n)for(unsigned j=0;j<count[n];++j){
            const unsigned bits=symbols[offset[n]+j];
            if(n+bits>10)continue;
            const unsigned base=(first[n]+j)<<(10-n);
            for(unsigned i=0;i<(1u<<(10-n));++i){
                int v=int(i>>(10-n-bits));
                if(bits&&v<(1<<(bits-1)))v-=(1<<bits)-1;
                fast[base+i]={Byte(n+bits),0,std::int16_t(v)};
            }
        }
    }
    // With three unstuffed bytes the prefix also covers the following
    // eight-bit AC lookup. A short EOB here proves the entire block flat.
    // Do not consume partial codes, escape bytes or marker prefixes.
    int difference(Bits& b,unsigned precision,const Huffman& ac,bool& eob)const{
        eob=false;
#ifndef CPV_JPEG_FORCE_SCALAR
        if(!fast.empty()&&b.c.data.size()-b.c.p>=3){
            const auto* next=b.c.data.data()+b.c.p;
            if(next[0]!=255&&next[1]!=255&&next[2]!=255){
                const auto window=(b.value<<24)|(unsigned(next[0])<<16)|(unsigned(next[1])<<8)|next[2];
                const auto hit=fast[(window>>(14+b.left))&1023];
                if(hit.bits){
                    auto left=24+b.left-hit.bits;
                    const auto acCode=ac.lookup[(window>>(left-8))&255];
                    if(acCode&&acCode<16){left-=acCode;eob=true;}
                    const auto used=3-left/8;
                    if(used){b.c.p+=used;b.value=next[used-1];}
                    b.left=left&7;
                    return hit.value;
                }
            }
        }
#endif
        auto n=decode(b);
        if(n>precision+3)throw ScanDamage("JPEG DC category");
        return b.receive(n);
    }
    void prepareAc(){
        // Decode the Huffman code and the magnitude together if both fit.
        // Leave ZRL, invalid runs and longer entries on the checked reader.
        // Combine more complete run/magnitude pairs without speculatively
        // reading across a marker or accepting an oversized AC category.
        fast.assign(4096,AcCode{});
        for(unsigned n=1;n<=12;++n)for(unsigned j=0;j<count[n];++j){
            const unsigned symbol=symbols[offset[n]+j],bits=symbol&15;
            if(bits>10||(!bits&&symbol))continue;
            const unsigned base=(first[n]+j)<<(12-n);
            if(n+bits>12){
                // The code fits but the amplitude extends past the prefix.
                // Record its width in the otherwise unused zero-length entry.
                // Short and progressive readers still see a miss.
                std::fill_n(fast.begin()+base,1u<<(12-n),
                            AcCode{0,Byte(symbol>>4),std::int16_t((n<<4)|bits)});
                continue;
            }
            for(unsigned i=0;i<(1u<<(12-n));++i){
                int v=int(i>>(12-n-bits));
                if(bits&&v<(1<<(bits-1)))v-=(1<<bits)-1;
                fast[base+i]={Byte(n+bits),Byte(symbol>>4),std::int16_t(v)};
            }
        }
    }
    unsigned decode(Bits& b) const{
        if(!ready)fail("JPEG missing Huffman table");
        // Peek without consuming a stuffed byte or crossing a restart.
        if(!b.c.done()&&b.c.data[b.c.p]!=255){
            const auto next=b.c.data[b.c.p];
            const auto index=((b.value<<(8-b.left))|(next>>b.left))&255;
            if(auto hit=lookup[index]){
                if((hit&15)>b.left){++b.c.p;b.value=next;b.left+=8;}
                b.left-=hit&15;
                return hit>>4;
            }
        }
        unsigned code=0;
        for(unsigned n=1;n<=16;++n){
            code=(code<<1)|b.bit();
            if(code>=first[n]&&code-first[n]<count[n])return symbols[offset[n]+code-first[n]];
        }
        throw ScanDamage("JPEG invalid Huffman code");
    }
};
using Block=std::array<int,64>;
// SOF2 coefficients are range checked on every write. Widen only the
// current block for dequantization and the shared scalar/AVX2 IDCT.
using Progressive=std::array<std::int16_t,64>;
using Samples=std::array<Byte,64>;
Byte sample(double v){return static_cast<Byte>(std::lround(std::clamp(v,0.0,255.0)));}
#include "jpeg_arithmetic.inc"
// Large SOF2 images can exceed the plane budget even with an 8:1
// overview. Keep exact DC separately and pack only nonzero AC values.
// AC scans visit a single component in raster order. One group is
// mutable while scanning, then the index is read-only for parallel IDCT.
struct PackedScans {
    static constexpr unsigned span=128;
    struct Group {
        std::array<std::uint64_t,span> masks{};
        std::array<std::uint16_t,span> starts{};
        std::vector<std::int16_t> values;
    };
    std::vector<Group> groups;
    std::vector<std::int16_t> dc;
    std::array<Progressive,span> tile;
    std::size_t active=std::size_t(-1);
    PackedScans(std::size_t blocks,std::uint64_t& available){
        const auto count=(blocks+span-1)/span;
        const auto bytes=sizeof(PackedScans)+count*sizeof(Group)+blocks*sizeof(std::int16_t);
        if(bytes>available)fail("JPEG packed directory budget");
        available-=bytes;
        groups.resize(count);dc.resize(blocks);
    }
    void get(std::size_t i,Progressive& block)const{
        block.fill(0);block[0]=dc[i];
        const auto& group=groups[i/span];
        auto j=group.starts[i%span];
        for(auto mask=group.masks[i%span];mask;mask&=mask-1)
            block[std::countr_zero(mask)]=group.values[j++];
    }
    void flush(std::uint64_t& available){
        if(active==std::size_t(-1))return;
        auto& group=groups[active];
        unsigned count=0;
        const auto n=std::min<std::size_t>(span,dc.size()-active*span);
        for(unsigned j=0;j<n;++j){
            const auto& b=tile[j];
            std::uint64_t mask=0;
            for(unsigned k=1;k<64;++k)if(b[k])mask|=1ull<<k;
            group.starts[j]=std::uint16_t(count);
            group.masks[j]=mask;
            count+=std::popcount(mask);
        }
        available+=group.values.size()*sizeof(std::int16_t);
        if(count*sizeof(std::int16_t)>available)fail("JPEG packed AC budget");
        available-=count*sizeof(std::int16_t);
        if(count!=group.values.size())std::vector<std::int16_t>(count).swap(group.values);
        unsigned out=0;
        for(unsigned j=0;j<n;++j)
            for(auto mask=group.masks[j];mask;mask&=mask-1)
                group.values[out++]=tile[j][std::countr_zero(mask)];
        active=std::size_t(-1);
    }
    Progressive& edit(std::size_t i,std::uint64_t& available){
        if(i/span!=active){
            flush(available);active=i/span;
            for(std::size_t j=0;j<span&&active*span+j<dc.size();++j)
                get(active*span+j,tile[j]);
        }
        return tile[i%span];
    }
};
struct Component {
    unsigned id=0,h=0,v=0,q=0,dc=0,ac=0;
    int predictor=0;
    unsigned sw=0,sh=0,fullw=0,fullh=0;
    std::vector<Byte> plane;
    std::vector<std::uint16_t> widePlane;
    bool sharedRow=false;
    unsigned bw=0,bh=0;
    std::vector<Progressive> coefficients;
    std::unique_ptr<PackedScans> packed;
    std::array<int,64> approximation{};
    std::array<unsigned,64> progressiveQuant{};
    bool quantLocked=false,sequentialDone=false;
};
// At most 65536 checkpoints across and down the image. Store the reader's
// bit reservoir as well as the byte offset, restart number and DC predictors.
struct RowStart {
    std::size_t pos;
    unsigned value,left,rst;
    std::array<int,3> dc{};
};
struct IndexedJpeg final:PhotoDetail {
    std::vector<Byte> bytes;
    std::vector<RowStart> rows;
    unsigned mw{},mh{},stride{64},perRow{};
    Image region(unsigned,unsigned,unsigned,unsigned,std::stop_token)const override;
};
struct ProgressiveJpeg final:PhotoDetail {
    std::vector<Byte> bytes;
    std::array<Component,4> coded;
    unsigned ncomp{},maxh{},maxv{};
    bool rgb{};
    Image region(unsigned,unsigned,unsigned,unsigned,std::stop_token)const override;
};
struct Window {
    const IndexedJpeg& index;
    unsigned firstX,firstY,endX,endY;
    std::stop_token stop;
};
struct Decoder {
    IndexedJpeg* indexing{};
    std::uint64_t packedBudget{};
    bool retainScans=false;
    const Window* crop{};
    Cursor c;
    const CmykIcc* tiffInk{};
    std::array<std::array<unsigned,64>,4> quant{};
    std::array<bool,4> haveQuant{},wideQuant{};
    std::array<Huffman,4> dc{},ac{};
    std::array<Component,4> comp{};
    std::array<unsigned,4> order{};
    unsigned width=0,height=0,ncomp=0,maxh=0,maxv=0,restart=0;
    int adobe=-1;
    bool repeatedBlackId=false;
    bool avi1=false,seenDht=false,jfif=false,progressive=false,extended=false;
    unsigned precision=8;
    bool arithmetic=false;
    std::array<unsigned,16> dcCondition{}, acCondition{};
    void conditioning(View payload){
        Cursor settings{payload};
        if(payload.empty())fail("JPEG empty DAC");
        while(!settings.done()){
            const auto key=settings.byte(), value=settings.byte();
            if(key<16 && (value&15)<=(value>>4))dcCondition[key]=value;
            else if(key>=16 && key<32 && value<64)acCondition[key-16]=value;
            else fail("JPEG invalid DAC");
        }
    }
    void arithmeticBlock(JpegArithmetic& engine,unsigned index,Progressive& block,
                         unsigned start,unsigned end,unsigned high,unsigned low){
        auto& p=comp[index];
        if(!start){
            if(high){
                if(engine.fixed())block[0]|=std::int16_t(1<<low);
            }else{
                p.predictor+=engine.difference(p.dc,index,dcCondition[p.dc]);
                if(p.predictor < -(8<<precision) || p.predictor >= (8<<precision))fail("JPEG arithmetic DC");
                setCoefficient(block[0],p.predictor,low);
            }
            start=1;
        }
        if(start>end)return;
        if(high)engine.refineAC(block,p.ac,start,end,low);
        else engine.firstAC(block,p.ac,start,end,low,acCondition[p.ac]);
    }
    unsigned scans=0;
    bool pendingLines=false;
    // ISO 18477-9. Collect one ordered APP11 box instance. A missing or
    // unsupported enhancement must leave the backwards-compatible base usable.
    bool xt=false;
    unsigned alphaMode=0,matte[3]{};
    unsigned alphaSize=0,alphaId=0,sequence=1;
    std::vector<Byte> alpha;
    void extension(View p){
        if(p.size()<16||p[0]!='J'||p[1]!='P'||expectedWidth||blp||!sensor.empty())return;
        auto word=[&](unsigned i){return unsigned(256*p[i]+p[i+1]);};
        auto longword=[&](unsigned i){return (word(i)<<16)|word(i+2);};
        unsigned id=word(2),index=longword(4),len=longword(8),type=longword(12);
        if(type==0x66747970&&index==1&&len>=16&&p.size()==len+8ull&&longword(16)==0x6a707874)
            xt=true;
        if(!xt)return;
        if(type==0x41535043&&index==1&&p.size()>=34&&longword(16)==18&&longword(20)==0x414d554c)
        {
            alphaMode=p[24]>>4;
            for(unsigned i=0;i<3;++i)matte[2-i]=word(26+2*i);
        }
        if(type!=0x414c4641||len<=8||len>32u*1024*1024||index!=sequence)return;
        if(index==1){alphaSize=len-8;alphaId=id;}
        if(len-8!=alphaSize||id!=alphaId||p.size()-16>alphaSize-alpha.size())return;
        alpha.insert(alpha.end(),p.begin()+16,p.end());
        ++sequence;
    }
    Image composite(Image image){
        if(alphaMode<1||alphaMode>3||alphaSize!=alpha.size()||alphaSize<4||alpha[0]!=255||alpha[1]!=216||partial)
            return image;
        try{
            Decoder mask(alpha,denominator);
            mask.expectedWidth=width;mask.expectedHeight=height;
            auto plane=mask.run();
            if(mask.ncomp==1&&plane.width==image.width&&plane.height==image.height)
                for(std::size_t i=0;i<image.pixels.size();i+=4){
                    auto p=image.pixels.data()+i;
                    int a=p[3]=plane.pixels[i];
                    if(alphaMode==1)continue;
                    // Convert associated SDR codes to straight BGRA. For
                    // mode 3 remove the declared matte before division.
                    for(unsigned j=0;j<3;++j){
                        int bg=alphaMode==3?int(std::min(255u,matte[j])):0;
                        int value=int(p[j])*255-bg*(255-a);
                        p[j]=a?Byte(std::clamp((value+a/2)/a,0,255)):0;
                    }
                }
        }catch(const std::runtime_error&){}
        return image;
    }
    unsigned denominator=1,expectedWidth=0,expectedHeight=0;
    bool blp=false;
    JpegZeroBased zeroBased=JpegZeroBased::YCbCr;
    bool tiff=false,loadingTables=false;
    bool display=false,partial=false;
    unsigned fullRows=0;
    bool completeDC=false;
    bool tiffStudio=false;
    TiffJpegMode mode=TiffJpegMode::normal;
    unsigned tiffWidth=0,tiffHeight=0,tiffPhoto=0,tiffH=1,tiffV=1,tiffDepth=8;
    unsigned globalDC=0,globalAC=0;
    explicit Decoder(View b,unsigned reduction=1):c{b},denominator(reduction){dcCondition.fill(16);acCondition.fill(5);}
    unsigned outputWidth() const{return (width+denominator-1)/denominator;}
    unsigned outputHeight() const{return (height+denominator-1)/denominator;}
    JpegResidual* residual{};
    bool jng12=false,wideColour=false;
    std::vector<std::uint16_t> sensor;
    Samples idct(const Block& block,std::uint16_t* output=nullptr,unsigned stride=0) const{
        if(precision==8)return jpeg_idct::reduced(block,denominator);
        // Keep all twelve bits through the transform. Average basis functions
        // at thumbnail scale before conversion to the 8-bit display range.
        const auto& a=jpeg_idct::basis();
        const unsigned side=8/denominator;
        jpeg_idct::Basis weights{},temp{};
        for(unsigned u=0;u<8;++u)for(unsigned x=0;x<8;++x)
            weights[u][x/denominator]+=a[u][x]/denominator;
        for(unsigned v=0;v<8;++v)for(unsigned u=0;u<8;++u)if(block[v*8+u])
            for(unsigned x=0;x<side;++x)temp[v][x]+=block[v*8+u]*weights[u][x];
        Samples result{};
        for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){
            double sum=0;
            for(unsigned v=0;v<8;++v)sum+=temp[v][x]*weights[v][y];
            auto v=std::uint16_t(std::clamp(2048.5+sum*0.25,0.0,4095.0));
            if(output)output[y*stride+x]=v;
            else result[y*side+x]=jng12?Byte((unsigned(v)*255+2047)/4095):Byte(v>>4);
        }
        return result;
    }
    void storeWide(Component& p,const Block& block,unsigned bx,unsigned by) const{
        const unsigned side=8/denominator,x=bx*side,y=by*side;
        if(x>=p.sw||y>=p.sh)return;
        std::uint16_t codes[64];
        idct(block,codes,side);
        for(unsigned j=0;j<side&&y+j<p.sh;++j)
            std::copy_n(codes+j*side,std::min(side,p.sw-x),p.widePlane.data()+std::size_t(y+j)*p.sw+x);
    }
    // Keep 12-bit JNG samples through centred chroma interpolation and
    // colour conversion. Only the final straight BGRA surface is eight bit.
    Image renderWide(bool rgb)const{
        const auto w=outputWidth(),h=outputHeight();
        Image out{w,h,std::vector<Byte>(std::size_t(w)*h*4)};
        raw::rows(h,w,[&](unsigned first,unsigned last){
            auto scale=[](double v){return Byte(std::clamp(v,0.,4095.)*(255./4095.)+.5);};
            for(unsigned y=first;y<last;++y)for(unsigned x=0;x<w;++x){
                auto value=[&](const Component& p)->double{
                    auto at=[&](unsigned u,unsigned v){return unsigned(p.widePlane[std::size_t(v)*p.sw+u]);};
                    if(p.h==maxh&&p.v==maxv)return at(x,y);
                    const auto u=axis(x,p.h,maxh,p.sw),v=axis(y,p.v,maxv,p.sh);
                    auto row=[&](unsigned j){return at(u.a,j)*(u.den-u.weight)+at(u.b,j)*u.weight;};
                    return double(row(v.a)*(v.den-v.weight)+row(v.b)*v.weight)/(u.den*v.den);
                };
                auto* dst=out.pixels.data()+4*(std::size_t(y)*w+x);
                const double l=value(comp[0]),a=value(comp[1]),b=value(comp[2]);
                dst[0]=scale(rgb?b:l+1.772*(a-2048));
                dst[1]=scale(rgb?a:l-.344136*(a-2048)-.714136*(b-2048));
                dst[2]=scale(rgb?l:l+1.402*(b-2048));
                dst[3]=255;
            }
        });
        return out;
    }
    void planeSize(Component& p){
        p.fullw=(width*p.h+maxh-1)/maxh;p.fullh=(height*p.v+maxv-1)/maxv;
        p.sw=(p.fullw+denominator-1)/denominator;
        p.sh=(p.fullh+denominator-1)/denominator;
    }
    void dqt(View payload){
        Cursor s{payload};if(s.done())fail("JPEG empty DQT");
        while(!s.done()){
            const auto spec=s.byte(),precision=spec>>4,id=spec&15;
            if(precision>1||id>3)fail("JPEG unsupported quantization table");
            // A complete local 8-bit DQT overrides the shared table in
            // this strip's private decoder. Never mutate another tile.
            if(tiff&&precision)fail("TIFF JPEG quantization table");
            for(auto index:zigzag){
                const auto v=precision?s.word():s.byte();
                if(!v)fail("JPEG zero quantizer");
                quant[id][index]=v;
            }
            wideQuant[id]=precision!=0;haveQuant[id]=true;
        }
    }
    void dht(View payload){
        Cursor s{payload};if(s.done())fail("JPEG empty DHT");
        while(!s.done()){
            auto spec=s.byte();if((spec&0xef)>3)fail("JPEG Huffman selector");
            if(tiff){
                auto& mask=(spec&16)?globalAC:globalDC;
                const auto bit=1u<<(spec&3);
                if(!loadingTables&&(mask&bit))fail("TIFF JPEG global Huffman redefinition");
                if(loadingTables)mask|=bit;
            }
            auto& h=(spec&16)?ac[spec&3]:dc[spec&3];
            h.read(s);
            h.fast.clear();
#ifndef CPV_JPEG_FORCE_SCALAR
            h.spans.clear();
#endif
        }
    }
    void frame(View payload){
        if(ncomp)fail("JPEG duplicate SOF");
        if(tiff&&tiffDepth!=8)fail("TIFF JPEG precision mismatch");
        Cursor s{payload};
        precision=s.byte();
        if(precision!=8 && (precision!=12||!(extended||progressive)))fail("JPEG sample precision");
        height=s.word();width=s.word();ncomp=s.byte();
        if(!height&&!tiff&&!arithmetic&&sensor.empty()&&!expectedWidth){
            height=jpeg_scan_lines(c.data.subspan(c.p));
            pendingLines=true;
        }
        if(expectedWidth&&(width!=expectedWidth||height!=expectedHeight))fail("BMP JPEG geometry");
        const auto area=std::uint64_t(width)*height;
        if(!width||!height||(area>budget/4&&(!display||arithmetic||extended||area>budget||(progressive&&(precision!=8||ncomp==4))))||(ncomp!=1&&ncomp!=3&&ncomp!=4))
            fail("JPEG frame dimensions or components");
        if(!sensor.empty()&&(width!=tiffWidth||height!=tiffHeight||precision!=12||
           ncomp!=1||!extended||arithmetic||progressive))fail("DNG JPEG geometry");
        unsigned blocks=0;
        for(unsigned i=0;i<ncomp;++i){
            auto& p=comp[i];p.id=s.byte();auto hv=s.byte();p.h=hv>>4;p.v=hv&15;p.q=s.byte();
            if(!p.h||p.h>4||!p.v||p.v>4||p.q>3)fail("JPEG sampling or quant selector");
            for(unsigned j=0;j<i;++j)if(comp[j].id==p.id){
                // Some four-channel Adobe exports reuse the first ID for
                // black. Resolve only a single, fully ordered scan.
                if(!display||tiff||progressive||extended||arithmetic||adobe<0||
                   ncomp!=4||i!=3||j!=0)fail("JPEG duplicate component");
                repeatedBlackId=true;
            }
            maxh=std::max(maxh,p.h);maxv=std::max(maxv,p.v);blocks+=p.h*p.v;
        }
        if(!s.done()||blocks>10)fail("JPEG frame layout");
        if(residual){
            if(arithmetic||progressive||maxh!=1||maxv!=1||ncomp>3||area>budget/(2*ncomp))
                fail("JPEG XT residual layout");
            residual->precision=precision;residual->channels=ncomp;
            residual->codes.resize(std::size_t(area)*ncomp);
        }
        if(tiff){
            const unsigned expectedComponents=tiffPhoto==5||mode==TiffJpegMode::rgba?4:tiffPhoto==2||tiffPhoto==6?3:1;
            if(width!=tiffWidth||height!=tiffHeight||ncomp!=expectedComponents)fail("TIFF JPEG frame mismatch");
            if(tiffPhoto==6&&!tiffH&&!tiffV){tiffH=comp[0].h;tiffV=comp[0].v;}
            for(unsigned i=0;i<ncomp;++i){
                if(comp[i].h!=(i==0?tiffH:1)||comp[i].v!=(i==0?tiffV:1))fail("TIFF JPEG sampling mismatch");
            }
        }
        // Noninterleaved grayscale MCU is one block regardless of frame sampling.
        if(ncomp==1){comp[0].h=comp[0].v=maxh=maxv=1;}
    }
    bool coefficients(Bits& b,Component& p,Block& block,bool direct){
#ifndef CPV_JPEG_FORCE_SCALAR
        if(denominator==8&&direct&&!ac[p.ac].spans.empty()){
            bool eob=ac[p.ac].thumbnailBlock(b,dc[p.dc],p.predictor);
            block[0]=p.predictor*int(quant[p.q][0]);
            return eob;
        }
#endif
        unsigned k=1;
#if defined(__APPLE__) && defined(CPV_ARM64) && !defined(CPV_JPEG_FORCE_SCALAR)
        // Decode short sequential blocks from one prefix. Commit only full
        // codes. A marker, short input or missing entry stays with Bits.
        const auto& dcTable=dc[p.dc].fast;
        const auto& acTable=ac[p.ac].fast;
        // A RAW preview usually requests one sample per DCT block. Walk
        // its AC symbols with the same lookahead and run checks, but never
        // clear, dequantize or store AC values which cannot affect DC.
        if(precision==8&&!decode_policy.scalar&&!dcTable.empty()&&!acTable.empty()&&b.c.data.size()-b.c.p>=8){
            const auto* src=b.c.data.data()+b.c.p;
            std::uint64_t word;
            std::memcpy(&word,src,8);
            if(!((~word-0x0101010101010101ull)&word&0x8080808080808080ull)){
                const auto bits=(std::uint64_t(b.value)<<56)|(std::byteswap(word)>>8);
                unsigned left=56+b.left;
                auto change=dcTable[(bits>>(left-10))&1023];
                if(change.bits){
                    left-=change.bits;
                    p.predictor+=change.value;
                    if(p.predictor< -2048||p.predictor>=2048)throw ScanDamage("JPEG DC predictor range");
                    const auto& q=quant[p.q];
                    block[0]=p.predictor*int(q[0]);
                    auto hit=acTable[(bits>>(left-12))&4095];
                    const bool dcSample=denominator==8;
                    if(!dcSample&&(!direct||hit.value||!hit.bits))std::fill(block.begin()+1,block.end(),0);
                    bool end=false;
                    while(hit.bits){
                        left-=hit.bits;
                        if(!hit.value){end=true;break;}
                        k+=hit.run;
                        if(k>=64)throw ScanDamage("JPEG invalid AC run");
                        if(!dcSample){
                            auto pos=zigzag[k];
                            block[pos]=int(hit.value)*int(q[pos]);
                        }
                        ++k;
                        if(left<12||k==64)break;
                        hit=acTable[(bits>>(left-12))&4095];
                    }
                    unsigned used=7-left/8;
                    if(used){b.c.p+=used;b.value=src[used-1];}
                    b.left=left&7;
                    if(end||k==64)return k==1;
                    return remainingAc(b,p,block,k);
                }
            }
        }
#endif
        bool eob;
        p.predictor+=dc[p.dc].difference(b,precision,ac[p.ac],eob);
        // Bound predictor on corrupt input before multiplication.
        if(p.predictor< -(8<<precision)||p.predictor>=(8<<precision))throw ScanDamage("JPEG DC predictor range");
        // A direct store only reads element zero on the EOB path. All
        // IDCT paths, including averaged 2x/4x reductions, need the rest.
        if(!eob||!direct)block.fill(0);
        block[0]=p.predictor*int(quant[p.q][0]);
        if(eob)return true;
        return remainingAc(b,p,block,k);
    }
    bool remainingAc(Bits& b,Component& p,Block& block,unsigned k){
        while(k<64){
#ifndef CPV_JPEG_FORCE_SCALAR
            const auto& table=ac[p.ac].fast;
            if(!table.empty()&&b.c.data.size()-b.c.p>=4){
                // Peek four ordinary bytes. Consume only complete codes
                // and leave the cursor on the first unconsumed byte.
                const auto* next=b.c.data.data()+b.c.p;
                unsigned ahead=4;
                std::uint64_t word=0;
#if defined(__APPLE__) && defined(CPV_ARM64)
                // A single unaligned load covers seven more entropy bytes
                // plus the residual bits. A marker in any candidate byte
                // returns to the bounded short lookahead.
                if(b.c.data.size()-b.c.p>=8){
                    std::uint64_t v;
                    std::memcpy(&v,next,8);
                    auto nonFF=~v;
                    if(!((nonFF-0x0101010101010101ull)&v&0x8080808080808080ull)){
                        word=std::byteswap(v)>>8;
                        ahead=7;
                    }
                }
#endif
                if(ahead==7||(next[0]!=255&&next[1]!=255&&next[2]!=255&&next[3]!=255)){
                    if(ahead==4)word=(unsigned(next[0])<<24)|(unsigned(next[1])<<16)|
                                       (unsigned(next[2])<<8)|next[3];
                    const auto buffer=(std::uint64_t(b.value)<<(8*ahead))|word;
                    unsigned remaining=8*ahead+b.left;
                    bool done=false;
                    do{
                        auto hit=table[(buffer>>(remaining-12))&4095];
                        if(!hit.bits){
                            if(!hit.value)break;
                            const auto size=unsigned(hit.value)&15;
                            const auto used=(unsigned(hit.value)>>4)+size;
                            if(used>remaining)break;
                            const int mask=(1<<size)-1;
                            const int v=int(buffer>>(remaining-used))&mask;
                            hit.value=std::int16_t(v<(1<<(size-1))?v-mask:v);
                            hit.bits=Byte(used);
                        }
                        remaining-=hit.bits;
                        if(!hit.value){done=true;break;}
                        k+=hit.run;
                        if(k>=64)throw ScanDamage("JPEG invalid AC run");
                        if(denominator!=8||precision!=8){
                            auto pos=zigzag[k];
                            block[pos]=int(hit.value)*int(quant[p.q][pos]);
                        }
                        ++k;
                    }while(remaining>=12&&k<64);
                    const auto bytes=ahead-remaining/8;
                    b.left=remaining&7;
                    if(bytes){b.c.p+=bytes;b.value=next[bytes-1];}
                    if(done||k==64)break;
                    if(remaining<12)continue;
                }
            }
#endif
            auto sym=ac[p.ac].decode(b);
            if(!sym)break;
            auto run=sym>>4,size=sym&15;
            if(!size){
                if(run!=15||k+16>64)throw ScanDamage("JPEG invalid zero run");
                k+=16;continue;
            }
            if(size>precision+2||k+run>=64)throw ScanDamage("JPEG invalid AC run");
            k+=run;auto pos=zigzag[k++];
            if(denominator==8&&precision==8){b.get(size);continue;} // The 1x1 IDCT uses DC alone.
            block[pos]=b.receive(size)*int(quant[p.q][pos]);
        }
        return k==1;
    }
    void store(Component& p,const Samples& block,unsigned bx,unsigned by){
        const unsigned side=8/denominator;
        if(bx*side>=p.sw)return;
        const auto pitch=std::size_t(p.sw)*(p.sharedRow?4:1);
#if defined(__APPLE__) && defined(CPV_ARM64)
        if(side==8&&(bx+1)*8<=p.sw&&(by+1)*8<=p.sh){
            auto* d=p.plane.data()+by*8*pitch+bx*8;
            for(unsigned y=0;y<8;++y)std::memcpy(d+y*pitch,block.data()+y*8,8);
            return;
        }
#endif
        const auto n=std::min(side,p.sw-bx*side);
        for(unsigned y=0;y<side&&by*side+y<p.sh;++y){
            auto dst=p.plane.data()+(by*side+y)*pitch+bx*side;
            if(n==8)std::copy_n(block.data()+y*8,8,dst);
            else std::copy_n(block.data()+y*side,n,dst);
        }
    }
    struct Axis{unsigned a,b,weight,den;};
    static Axis axis(unsigned pos,unsigned factor,unsigned maximum,unsigned size){
        // Sample centers: (pos + 0.5)*factor/maximum - 0.5.
        // Clamp to valid, unpadded sample extents, including odd edges.
        const int numerator=int((2*pos+1)*factor)-int(maximum);
        const unsigned den=2*maximum;
        if(numerator<=0)return {0,0,0,den};
        const auto n=static_cast<unsigned>(numerator);
        const unsigned a=n/den;
        if(a>=size-1)return {size-1,size-1,0,den};
        return {a,a+1,n%den,den};
    }
    Byte at(const Component& p,unsigned x,unsigned y) const{
        if(p.h==maxh&&p.v==maxv)return p.plane[std::size_t(y)*p.sw+x];
        auto ax=axis(x,p.h,maxh,p.sw),ay=axis(y,p.v,maxv,p.sh);
        auto s=[&](unsigned xx,unsigned yy){return unsigned(p.plane[std::size_t(yy)*p.sw+xx]);};
        const auto top=s(ax.a,ay.a)*(ax.den-ax.weight)+s(ax.b,ay.a)*ax.weight;
        const auto bottom=s(ax.a,ay.b)*(ax.den-ax.weight)+s(ax.b,ay.b)*ax.weight;
        const auto den=ax.den*ay.den;
        return static_cast<Byte>((top*(ay.den-ay.weight)+bottom*ay.weight+den/2)/den);
    }
    void prepareProgressive(){
        std::uint64_t planes=0,coefficients=0,largest=0;
        const unsigned cols=(width+maxh*8-1)/(maxh*8),rows=(height+maxv*8-1)/(maxv*8);
        for(unsigned i=0;i<ncomp;++i){
            auto& p=comp[i];
            planeSize(p);
            p.bw=cols*p.h;p.bh=rows*p.v;p.approximation.fill(-1);
            planes+=std::uint64_t(p.sw)*p.sh;
            largest=std::max(largest,std::uint64_t(p.sw)*p.sh);
            coefficients+=std::uint64_t(p.bw)*p.bh*sizeof(Progressive);
        }
        // Each component releases its coefficient storage before the next
        // plane is allocated. The output follows the last such release.
        const auto raster=[&]{return planes+std::uint64_t(outputWidth())*outputHeight()*4;};
        const bool simple=display&&!arithmetic&&precision==8&&ncomp<=3;
        wideColour=jng12&&precision==12&&ncomp==3&&coefficients+2*planes<=budget&&raster()+planes<=budget;
        const bool oversized=coefficients+largest>budget||raster()>budget;
        if(oversized&&!simple)fail("JPEG progressive combined budget");
        if(oversized){
            // Only change the requested scale when the old path could not
            // return an image. Leave enough room for the spectral bands.
            while(denominator<8&&raster()>budget/6){
                denominator*=2;planes=largest=0;
                for(unsigned i=0;i<ncomp;++i){
                    auto& p=comp[i];planeSize(p);
                    planes+=std::uint64_t(p.sw)*p.sh;
                    largest=std::max(largest,std::uint64_t(p.sw)*p.sh);
                }
            }
        }
        if(raster()>budget)fail("JPEG progressive overview budget");
        retainScans=simple&&indexing&&denominator!=1;
        const auto reserve=retainScans?raster():largest;
        const bool compact=coefficients+reserve>budget;
        packedBudget=budget-reserve;
        for(unsigned i=0;i<ncomp;++i){
            auto& p=comp[i];
            auto count=std::size_t(p.bw)*p.bh;
            if(compact)p.packed=std::make_unique<PackedScans>(count,packedBudget);
            else p.coefficients.resize(count);
        }
    }
    static void setCoefficient(std::int16_t& dst,int value,unsigned al){
        const auto scaled=std::int64_t(value)*(1u<<al);
        if(scaled < -32768 || scaled > 32767)fail("JPEG progressive coefficient range");
        dst=static_cast<std::int16_t>(scaled);
    }
    static void refine(Bits& bits,std::int16_t& coefficient,int step){
        if(bits.bit()&&(std::abs(coefficient)&step)==0){
            const int value=coefficient+(coefficient<0?-step:step);
            if(value < -32768 || value > 32767)fail("JPEG refinement range");
            coefficient=std::int16_t(value);
        }
    }
    void progressiveBlock(Bits& bits,Component& p,Progressive& block,
                          unsigned ss,unsigned se,unsigned ah,unsigned al,unsigned& eob){
        const int step=1<<al;
        if(!ss){
            if(!ah){
                auto n=dc[p.dc].decode(bits);if(n>precision+3)fail("JPEG progressive DC category");
                p.predictor+=bits.receive(n);
                if(p.predictor < -(8<<precision) || p.predictor >= (8<<precision))fail("JPEG progressive DC predictor");
                setCoefficient(block[0],p.predictor,al);
            }else if(bits.bit()){
                // DC uses the signed coefficient's next binary bit (towards +infinity).
                if((block[0]&step)==0)block[0]+=step;
            }
            return;
        }
        unsigned k=ss;
        if(!ah){
            if(eob){--eob;return;}
            while(k<=se){
#ifndef CPV_JPEG_FORCE_SCALAR
                // First AC passes share the sequential short-code table.
                // Entry zero means a long code or a progressive EOB run.
                // Leave both to the full reader, including marker stuffing.
                const auto& table=ac[p.ac].fast;
                if(!table.empty()&&bits.c.data.size()-bits.c.p>=2){
                    const auto* src=bits.c.data.data()+bits.c.p;
                    if(src[0]!=255&&src[1]!=255){
                        const auto word=(bits.value<<16)|(unsigned(src[0])<<8)|src[1];
                        const auto hit=table[(word>>(bits.left+4))&4095];
                        if(hit.bits){
                            const auto rest=bits.left+16-hit.bits;
                            const auto bytes=2-rest/8;
                            bits.left=rest&7;
                            if(bytes){bits.c.p+=bytes;bits.value=src[bytes-1];}
                            if(!hit.value)return;
                            k+=hit.run;
                            if(k>se)throw ScanDamage("JPEG progressive AC run");
                            setCoefficient(block[zigzag[k++]],hit.value,al);
                            continue;
                        }
                    }
                }
#endif
                const auto symbol=ac[p.ac].decode(bits);
                const unsigned run=symbol>>4,size=symbol&15;
                if(!size){
                    if(run==15){if(k+16>se+1)throw ScanDamage("JPEG progressive ZRL");k+=16;continue;}
                    eob=(1u<<run)+bits.get(run)-1;return;
                }
                if(size>precision+2||k+run>se)throw ScanDamage("JPEG progressive AC run");
                k+=run;setCoefficient(block[zigzag[k++]],bits.receive(size),al);
            }
            return;
        }
        if(!eob){
            while(k<=se){
                const auto symbol=ac[p.ac].decode(bits);
                unsigned run=symbol>>4,size=symbol&15;
                int fresh=0;
                if(size){
                    if(size!=1)throw ScanDamage("JPEG AC refinement size");
                    fresh=bits.bit()?step:-step;
                }else if(run!=15){
                    eob=(1u<<run)+bits.get(run);break;
                }else run=16;
                // Consume correction bits for existing nonzeros, counting only
                // zero coefficients towards the encoded run.
                while(k<=se){
                    auto& value=block[zigzag[k]];
                    if(value){refine(bits,value,step);++k;}
                    else if(run){--run;++k;if(!run&&!fresh)break;}
                    else break;
                }
                if(run)throw ScanDamage("JPEG AC refinement zero run");
                if(fresh){
                    if(k>se||block[zigzag[k]])throw ScanDamage("JPEG AC refinement placement");
                    block[zigzag[k++]]=std::int16_t(fresh);
                }
            }
        }
        if(eob){
            for(;k<=se;++k)if(auto& value=block[zigzag[k]];value)refine(bits,value,step);
            --eob;
        }
    }
    void progressiveScan(View payload,bool emptyDht){
        if(!ncomp||++scans>512)fail("JPEG progressive scan limit");
        if(scans==1)prepareProgressive();
        Cursor s{payload};const auto ns=s.byte();
        if(!ns||ns>ncomp)fail("JPEG progressive scan components");
        std::array<bool,4> seen{};
        for(unsigned i=0;i<ns;++i){
            auto id=s.byte(),selector=s.byte();unsigned j=0;
            while(j<ncomp&&comp[j].id!=id)++j;
            if(j==ncomp||seen[j]||(!arithmetic&&((selector>>4)>3||(selector&15)>3)))fail("JPEG progressive selector");
            seen[j]=true;order[i]=j;comp[j].dc=selector>>4;comp[j].ac=selector&15;
        }
        const auto ss=s.byte(),se=s.byte(),approx=s.byte(),ah=approx>>4,al=approx&15;
        if(!s.done()||ss>se||se>63||(!ss&&se)||(ss&&ns!=1)||al>13||ah>13||(ah&&ah!=al+1))
            fail("JPEG progressive scan parameters");
        // Some encoders emit FF C4 00 02 before a DC refinement scan.
        // That scan reads one raw bit per block and uses no Huffman table.
        if(emptyDht&&(ss||!ah))fail("JPEG empty DHT outside DC refinement");
        for(unsigned i=0;i<ns;++i){
            auto& p=comp[order[i]];
            if(!haveQuant[p.q]||(!arithmetic&&((!ss&&!ah&&!dc[p.dc].ready)||(ss&&!ac[p.ac].ready))))
                fail("JPEG progressive missing table");
            if(!p.quantLocked){p.progressiveQuant=quant[p.q];p.quantLocked=true;}
            else if(p.progressiveQuant!=quant[p.q])fail("JPEG progressive quant changed");
            if(ss&&p.approximation[0]<0)fail("JPEG AC before DC");
#ifndef CPV_JPEG_FORCE_SCALAR
            if(ss&&!ah&&!arithmetic&&!decode_policy.scalar&&width*height>=16384&&ac[p.ac].fast.empty())
                ac[p.ac].prepareAc();
#endif
            for(unsigned k=ss;k<=se;++k){
                if(p.approximation[k]!=(ah?static_cast<int>(ah):-1))fail("JPEG progressive scan order");
                p.approximation[k]=static_cast<int>(al);
            }
            p.predictor=0;
        }
        const bool interleaved=ns>1;
        const auto& single=comp[order[0]];
        const unsigned cols=interleaved?(width+maxh*8-1)/(maxh*8):(single.fullw+7)/8;
        const unsigned rows=interleaved?(height+maxv*8-1)/(maxv*8):(single.fullh+7)/8;
        auto engine=arithmetic?std::make_unique<JpegArithmetic>(c):nullptr;
        Bits bits{c};unsigned mcu=0,rst=0,eob=0;
        for(unsigned my=0;my<rows;++my)for(unsigned mx=0;mx<cols;++mx,++mcu){
            if(restart&&mcu&&mcu%restart==0){
                if(eob)fail("JPEG EOB run crosses restart");
                bits.align();
                if(c.missingMarker()||(display&&c.data[c.p]!=255))
                    throw ScanDamage("JPEG truncated restart marker");
                if(c.marker()!=0xd0+rst)fail("JPEG progressive restart sequence");
                if(engine)engine->restart();
                rst=(rst+1)&7;for(auto& p:comp)p.predictor=0;
            }
            for(unsigned i=0;i<ns;++i){
                auto& p=comp[order[i]];
                const unsigned h=interleaved?p.h:1,v=interleaved?p.v:1;
                for(unsigned by=0;by<v;++by)for(unsigned bx=0;bx<h;++bx){
                    const auto pos=std::size_t(my*v+by)*p.bw+mx*h+bx;
                    if(p.packed&&!ss){
                        Progressive dcBlock;
                        dcBlock[0]=p.packed->dc[pos];
                        progressiveBlock(bits,p,dcBlock,ss,se,ah,al,eob);
                        p.packed->dc[pos]=dcBlock[0];
                        continue;
                    }
                    auto& block=p.packed?p.packed->edit(pos,packedBudget):p.coefficients[pos];
                    if(engine)arithmeticBlock(*engine,order[i],block,ss,se,ah,al);
                    else progressiveBlock(bits,p,block,ss,se,ah,al,eob);
                }
            }
        }
        if(eob)fail("JPEG EOB run exceeds scan");
        // If a refinement ends with invalid fill bits, preserve only a
        // display that already had all DC components. Strict reads fail.
        if(display&&completeDC&&bits.left&&
           (bits.value&((1u<<bits.left)-1))!=((1u<<bits.left)-1))
            throw ScanDamage("JPEG progressive scan interrupted");
        bits.align();
        completeDC=std::all_of(comp.begin(),comp.begin()+ncomp,[](const auto& p){return p.approximation[0]>=0;});
    }
    Image finishProgressive(const ProgressiveJpeg* source=nullptr,unsigned mx=0,unsigned my=0,
                            std::stop_token stop={}){
        if(!scans&&!source)fail("JPEG missing progressive scans");
        for(unsigned i=0;i<ncomp;++i){
            auto& p=comp[i];
            if(!source&&(p.approximation[0]<0||!p.quantLocked))fail("JPEG missing progressive DC");
            if(p.packed)p.packed->flush(packedBudget);
            const auto& coded=source?source->coded[i]:p;
            if(wideColour)p.widePlane.resize(std::size_t(p.sw)*p.sh);
            else p.plane.resize(std::size_t(p.sw)*p.sh);
            raw::rows((p.fullh+7)/8,p.fullw*8,[&](unsigned first,unsigned last){
            for(unsigned by=first;by<last;++by)for(unsigned bx=0;bx<(p.fullw+7)/8;++bx){
                if(!bx&&stop.stop_requested())fail("JPEG detail cancelled");
                const auto pos=std::size_t(by+my*p.v)*coded.bw+bx+mx*p.h;
                Progressive unpacked;
                if(coded.packed)coded.packed->get(pos,unpacked);
                const auto& raw=coded.packed?unpacked:coded.coefficients[pos];
                // The 1/8 IDCT uses only DC. Match sample(128 + DC/8)
                // exactly, including ties, without dequantizing 63 AC terms.
                if(denominator==8&&precision==8){
                    const int dc=int(raw[0])*int(p.progressiveQuant[0]);
                    p.plane[std::size_t(by)*p.sw+bx]=Byte(std::clamp(128+((dc+4)>>3),0,255));
                    continue;
                }
                if(denominator==1&&precision==8&&std::all_of(raw.begin()+1,raw.end(),[](auto c){return !c;})){
                    // Use exact integer rounding only for the full DC kernel.
                    const int dc=int(raw[0])*int(p.progressiveQuant[0]);
                    Samples uniform;
                    uniform.fill(Byte(std::clamp(128+((dc+4)>>3),0,255)));
                    store(p,uniform,bx,by);
                    continue;
                }
                Block dequant;
                for(unsigned k=0;k<64;++k)dequant[k]=int(raw[k])*static_cast<int>(p.progressiveQuant[k]);
                if(wideColour)storeWide(p,dequant,bx,by);
                else store(p,idct(dequant),bx,by);
            }
            });
            if(!retainScans){
                p.packed.reset();
                std::vector<Progressive>().swap(p.coefficients);
            }
        }
        return render();
    }
    bool rgbColor() const{
        if(tiff)return tiffPhoto==2;
        bool rgb=false;
        if(ncomp==3){
            const bool rgbIds=comp[0].id=='R'&&comp[1].id=='G'&&comp[2].id=='B';
            // ISO/IEC 18477-4 includes Exif-only SOF1 base images numbered
            // from zero. Explicit Adobe transforms still take precedence.
            const bool yccIds=comp[0].id==1&&comp[1].id==2&&comp[2].id==3;
            const bool zeroIds=comp[0].id==0&&comp[1].id==1&&comp[2].id==2;
            if(adobe==0)rgb=true;
            // A few exporters leave the four-channel YCCK flag on a
            // three-channel YCbCr photo. Only trust an unambiguous order.
            else if(adobe==1||(display&&adobe==2&&yccIds))rgb=false;
            else if(adobe!=-1)fail("JPEG unsupported Adobe transform");
            else if(jfif||yccIds||(comp[0].id=='Y'&&comp[1].id=='C'&&comp[2].id=='c'))rgb=false;
            else if(zeroIds)rgb=zeroBased==JpegZeroBased::RGB;
            else if(rgbIds)rgb=true;
            else fail("JPEG unknown color component layout");
        }
        return rgb;
    }
    void prepareSequential(){
        std::uint64_t total=std::uint64_t(outputWidth())*outputHeight()*4;
        for(unsigned i=0;i<ncomp;++i){
            auto& p=comp[i];
            planeSize(p);
            total+=std::uint64_t(p.sw)*p.sh;
        }
        // For medium and large interleaved or planar JPEGs put Y at the
        // start of each output row. Expand in reverse chunks after all scans.
        // This saves one byte per pixel without changing the working limit.
        auto& first=comp[0];
        wideColour=jng12&&precision==12&&ncomp==3&&
            2*total-std::uint64_t(outputWidth())*outputHeight()*4<=budget;
        const bool share=!wideColour&&sensor.empty()&&ncomp==3&&first.h==maxh&&first.v==maxv&&
            std::uint64_t(first.sw)*first.sh>=1024*1024;
        if(share)total-=std::uint64_t(first.sw)*first.sh;
        // A 72 MP 2:1 INSP needs about 410 MiB for 4:2:2 and BGRA.
        // Only the standalone full-size camera view gets this allowance.
        // Reduced IDCT, progressive scans and embedded JPEG keep their caps.
        const bool panorama=display&&denominator==1&&!extended&&!arithmetic&&ncomp==3&&
            width==2*height&&has_insta360_trailer(c.data);
        if(total>(panorama?2*budget:budget)){
            // The actual sampling factors decide whether the full image fits.
            // Never reduce an image that fitted the previous memory budget.
            if(!display||extended||arithmetic||denominator>=8)fail("JPEG combined pixel budget");
            denominator*=2;
            return prepareSequential();
        }
        first.sharedRow=share;
        if(sensor.empty()&&!residual)for(unsigned i=0;i<ncomp;++i){
            auto& p=comp[i];
            if(wideColour)p.widePlane.resize(std::size_t(p.sw)*p.sh);
            else p.plane.resize(std::size_t(p.sw)*p.sh*(p.sharedRow?4:1));
        }
    }
#if defined(__APPLE__) && defined(CPV_PIXEL_OPS) && !defined(CPV_JPEG_FORCE_SCALAR)
    // Entropy prediction is sequential. The caller writes directly into
    // the next free batch while up to two workers transform distinct MCUs.
    // The component planes are allocated before any worker starts.
    struct ScanPipeline {
        struct Job { Block block;Component* component;unsigned x,y; };
        static constexpr unsigned batch=512;
        struct Batch {
            std::array<Job,batch> jobs;
            ScanPipeline* owner;
            dispatch_group_t group{};
            ~Batch(){
                if(group){
                    dispatch_group_wait(group,DISPATCH_TIME_FOREVER);
                    dispatch_release(group);
                }
            }
        };
        Decoder& decoder;
        DecodePolicy policy=decode_policy;
        Batch buffers[3];
        unsigned banks,bank=0,used=0;
        ScanPipeline(Decoder& owner,unsigned count):decoder(owner),banks(count){
            for(unsigned i=0;i<banks;++i){
                buffers[i].owner=this;
                buffers[i].group=dispatch_group_create();
                if(!buffers[i].group){banks=0;break;}
            }
        }
        void render(const Job* jobs,unsigned n) noexcept{
            for(unsigned i=0;i<n;++i){
                const auto& j=jobs[i];
                decoder.store(*j.component,jpeg_idct::transform(j.block),j.x,j.y);
            }
        }
        static void drain(void* context) noexcept{
            auto& work=*static_cast<Batch*>(context);
            ScopedDecodePolicy scope(work.owner->policy);
            work.owner->render(work.jobs.data(),batch);
        }
        Block& next(){return buffers[bank].jobs[used].block;}
        void commit(Component& p,unsigned x,unsigned y){
            auto& current=buffers[bank];
            auto& job=current.jobs[used++];
            job.component=&p;job.x=x;job.y=y;
            if(used!=batch)return;
            // Wait before handing off so that we never exceed the lane
            // reservation, even during a burst of simple blocks.
            bank=(bank+1)%banks;used=0;
            dispatch_group_wait(buffers[bank].group,DISPATCH_TIME_FOREVER);
            dispatch_group_async_f(current.group,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),&current,drain);
        }
        ~ScanPipeline(){
            // On truncation, finish exactly the committed blocks. No worker
            // may use the owner after destruction of the scan state.
            render(buffers[bank].jobs.data(),used);
            for(unsigned i=0;i<banks;++i)
                dispatch_group_wait(buffers[i].group,DISPATCH_TIME_FOREVER);
        }
    };
#endif
#ifndef CPV_JPEG_FORCE_SCALAR
    // RST markers are the only boundaries at which both the bit reader
    // and all DC predictors can be restarted independently. Keep the
    // ordinary scan intact for nonstandard fill, short reads and recovery.
    bool restartScan(unsigned cols,unsigned rows){
        const unsigned mcus=cols*rows;
        if(!restart||restart<4||mcus<2*restart||mcus/restart>65535)return false;
        const unsigned parts=(mcus+restart-1)/restart;
        std::vector<std::size_t> start{c.p};
        start.reserve(parts+1);
        auto pos=c.p;
        while(start.size()<=parts){
            if(pos>=c.data.size())return false;
            auto ff=static_cast<const Byte*>(std::memchr(c.data.data()+pos,255,c.data.size()-pos));
            if(!ff)return false;
            pos=std::size_t(ff-c.data.data())+1;
            if(pos==c.data.size())return false;
            const auto marker=c.data[pos++];
            if(!marker)continue;
            if(marker!=(start.size()==parts?0xd9:0xd0+((start.size()-1)&7)))return false;
            start.push_back(pos);
        }
        try{
            raw::rows(parts,unsigned(std::size_t(width)*height/parts),[&](unsigned begin,unsigned end){
                for(unsigned part=begin;part<end;++part){
                    Cursor slice{c.data.subspan(start[part],start[part+1]-2-start[part])};
                    Bits input{slice};
                    std::array<Component,3> local;
                    for(unsigned i=0;i<3;++i){
                        auto& p=comp[order[i]];
                        local[i].q=p.q;local[i].dc=p.dc;local[i].ac=p.ac;
                    }
                    const auto last=std::min(mcus,(part+1)*restart);
                    for(unsigned j=part*restart;j<last;++j){
                        const unsigned mx=j%cols,my=j/cols;
                        for(unsigned i=0;i<3;++i){
                            auto& p=comp[order[i]];
                            for(unsigned y=0;y<p.v;++y)for(unsigned x=0;x<p.h;++x){
                                Block block;
                                Samples samples;
                                const bool flat=coefficients(input,local[i],block,true);
                                if(denominator==8){
                                    const auto col=mx*p.h+x,row=my*p.v+y;
                                    if(col<p.sw&&row<p.sh)
                                        p.plane[std::size_t(row)*p.sw*(p.sharedRow?4:1)+col]=
                                            Byte((std::clamp(block[0],-1024,1016)+1028)>>3);
                                    continue;
                                }
                                if(flat)
                                    samples.fill(Byte((std::clamp(block[0],-1024,1016)+1028)>>3));
                                else samples=jpeg_idct::transform(block);
                                store(p,samples,mx*p.h+x,my*p.v+y);
                            }
                        }
                    }
                    if(!slice.done())throw ScanDamage("JPEG restart boundary");
                    if(part+1<parts)input.align(display);
                }
            });
        }catch(const std::runtime_error&){
            // A damaged interval may have completed after its neighbour
            // failed. Do not expose any of those samples in a partial view.
            for(auto& p:comp)std::fill(p.plane.begin(),p.plane.end(),0);
            return false;
        }
        c.p=start.back()-2;
        if(display)fullRows=height;
        for(unsigned i=0;i<3;++i)comp[i].sequentialDone=true;
        return true;
    }
#endif
    void sequentialScan(View payload){
        if(!ncomp||++scans>ncomp)fail("JPEG sequential scan count");
        if(crop){
            // The crop includes one MCU of context on each side. This
            // preserves centred chroma taps across adjacent display tiles.
            if(scans!=1||precision!=8||arithmetic||extended||ncomp>3||
               width!=crop->index.width||height!=crop->index.height)fail("JPEG detail layout");
            const auto w=std::min(width,crop->endX*maxh*8)-crop->firstX*maxh*8;
            const auto h=std::min(height,crop->endY*maxv*8)-crop->firstY*maxv*8;
            if(!w||!h||std::uint64_t(w)*h>budget/8)fail("JPEG detail budget");
            for(unsigned i=0;i<ncomp;++i){
                auto& p=comp[i];
                planeSize(p); // retain full scan dimensions for the grayscale MCU grid
                p.sw=(w*p.h+maxh-1)/maxh;
                p.sh=(h*p.v+maxv-1)/maxv;
                p.plane.resize(std::size_t(p.sw)*p.sh);
            }
        }else if(scans==1)prepareSequential();
        Cursor s{payload};const auto ns=s.byte();
        if(!ns||ns>ncomp)fail("JPEG sequential scan components");
        if(avi1&&display&&!extended&&!seenDht&&scans==1){
            // Abbreviated AVI1 baseline frames use the example Huffman
            // codes of ITU-T T.81, tables K.3 through K.6, when DHT is absent.
            dht(jpeg_standard_tables());
        }
        std::array<bool,4> seen{};
        for(unsigned i=0;i<ns;++i){
            auto id=s.byte();auto selector=s.byte();unsigned j=0;
            while(j<ncomp&&comp[j].id!=id)++j;
            if(repeatedBlackId){
                if(ns!=4||scans!=1||comp[i].id!=id)fail("JPEG ambiguous component order");
                j=i;
            }
            if(j==ncomp||seen[j]||(!arithmetic&&((selector>>4)>3||(selector&15)>3)))fail("JPEG scan selector");
            seen[j]=true;order[i]=j;auto& p=comp[j];
            if(p.sequentialDone)fail("JPEG duplicate sequential component");
            p.dc=selector>>4;p.ac=selector&15;p.predictor=0;
            if(!haveQuant[p.q]||(!arithmetic&&(!dc[p.dc].ready||!ac[p.ac].ready)))fail("JPEG missing table");
            if(wideQuant[p.q]&&!extended)fail("JPEG 16-bit quantization requires supported extended sequential mode");
#ifndef CPV_JPEG_FORCE_SCALAR
            if(!arithmetic&&width*height>=16384){
                if(denominator==8&&precision==8&&!decode_policy.scalar&&!residual&&sensor.empty()&&
                   std::size_t(width)*height>=1000000){
                    if(ac[p.ac].spans.empty())ac[p.ac].prepareSpans();
                }else if(ac[p.ac].fast.empty())ac[p.ac].prepareAc();
                if(!decode_policy.scalar&&width*height>=262144&&dc[p.dc].fast.empty())dc[p.dc].prepareDc();
            }
#endif
        }
        // Some Galaxy DNG previews use a zero Se in a baseline 4:2:0
        // scan with one restart per MCU row. This is not progressive DC.
        const bool rowRestart=!tiff&&!extended&&!arithmetic&&ns==3&&ncomp==3&&maxh==2&&maxv==2&&
                              restart==(width+15)/16;
        const auto first=s.byte(),last=s.byte();
        // Galaxy S23 Ultra 200 MP photos use the same zero Se convention
        // with DRI=4. Restrict it to standalone interleaved 8-bit 4:2:0
        // with real restarts. Still decode and validate all 63 AC positions.
        const bool shortRestart=display&&!tiff&&!extended&&!arithmetic&&precision==8&&
            ns==3&&ncomp==3&&restart==4&&width>64&&
            comp[0].h==2&&comp[0].v==2&&comp[1].h==1&&comp[1].v==1&&
            comp[2].h==1&&comp[2].v==1&&last==0;
        const bool phoneFill=rowRestart||shortRestart;
        if(first||(last!=63&&!(phoneFill&&last==0))||s.byte()!=0||!s.done())
            fail("JPEG non-sequential scan parameters");
        const bool interleaved=ns>1;
        const auto& single=comp[order[0]];
        const unsigned cols=interleaved?(width+maxh*8-1)/(maxh*8):(single.fullw+7)/8;
        const unsigned rows=interleaved?(height+maxv*8-1)/(maxv*8):(single.fullh+7)/8;
#ifndef CPV_JPEG_FORCE_SCALAR
        if(restart&&ns==3&&ncomp==3&&scans==1&&precision==8&&
           (denominator==1||(denominator==8&&!indexing))&&
           !extended&&!arithmetic&&!crop&&!tiff&&!residual&&sensor.empty()&&!wideColour&&
           !decode_policy.scalar&&!decode_policy.serial&&std::size_t(width)*height>=3000000&&
           restartScan(cols,rows))return;
#endif
        auto engine=arithmetic?std::make_unique<JpegArithmetic>(c):nullptr;
        Bits bits{c};unsigned mcu=0,rst=0;
        unsigned resume=0;
        // Resynchronise only within a bounded damaged entropy interval.
        // Never cross a structural marker, another scan or a wrong RST.
        auto recoverRestart=[&](bool consumed){
            if(!display||extended||engine||!restart||ns!=ncomp)return false;
            auto pos=c.p;
            if(consumed&&pos>=2&&c.data[pos-2]==255&&c.data[pos-1]==0xd0+rst)pos-=2;
            const auto stop=std::min(c.data.size(),pos+65536);
            while(pos+1<stop){
                if(c.data[pos]!=255){++pos;continue;}
                if(c.data[pos+1]==0){pos+=2;continue;}
                break;
            }
            if(pos+1>=stop||c.data[pos+1]!=0xd0+rst)return false;
            c.p=pos;bits.left=0;partial=true;
            return true;
        };

        const bool capture=indexing&&denominator>1&&ns==ncomp&&ncomp<=3&&
            !extended&&!arithmetic&&precision==8&&scans==1;
        if(capture){
            indexing->mw=maxh*8;indexing->mh=maxv*8;
            while(((cols-1)/indexing->stride+1)*rows>65536)indexing->stride*=2;
            indexing->perRow=(cols-1)/indexing->stride+1;
            indexing->rows.reserve(rows*indexing->perRow);
        }
        const unsigned x0=crop?crop->firstX:0,y0=crop?crop->firstY:0;
        const unsigned x1=crop?crop->endX:cols,y1=crop?crop->endY:rows;
        if(crop&&(ns!=ncomp||x1>cols||y1>rows))fail("JPEG detail bounds");
        const unsigned checkpoint=crop?x0/crop->index.stride:0;
        const unsigned startX=crop?checkpoint*crop->index.stride:0;
#if defined(__APPLE__) && defined(CPV_PIXEL_OPS) && !defined(CPV_JPEG_FORCE_SCALAR)
        // Use the same entropy/IDCT overlap for strict and viewer decodes.
        // On large planes the hand-off competes with the transform for
        // memory bandwidth. Keep those scans on the caller.
        const auto pixels=std::size_t(width)*height;
        const bool overlap=!engine&&!extended&&precision==8&&denominator==1&&ns==ncomp&&
            !crop&&!residual&&sensor.empty()&&!decode_policy.scalar&&pixels>=(2u<<20)&&
            (pixels<=(16u<<20)||c.data.size()>pixels/4);
        DecodeLanes lane(overlap?(pixels>=6u*1024*1024?3:2):1);
        std::unique_ptr<ScanPipeline> pipeline;
        if(lane.count()>1){
            pipeline.reset(new(std::nothrow) ScanPipeline(*this,lane.count()));
            if(pipeline&&!pipeline->banks)pipeline.reset();
        }
#endif
        for(unsigned my=y0;my<y1;++my){
          if(crop){
              if(crop->stop.stop_requested())fail("JPEG detail cancelled");
              const auto& row=crop->index.rows.at(my*crop->index.perRow+checkpoint);
              c.p=row.pos;bits.value=row.value;bits.left=row.left;rst=row.rst;
              mcu=my*cols+startX;
              for(unsigned i=0;i<ncomp;++i)comp[i].predictor=row.dc[i];
          }
          for(unsigned mx=startX;mx<x1;++mx,++mcu){
            if(capture&&!(mx&(indexing->stride-1))){
                RowStart row{c.p,bits.value,bits.left,rst};
                for(unsigned i=0;i<ncomp;++i)row.dc[i]=comp[i].predictor;
                indexing->rows.push_back(row);
            }
            if(restart&&mcu&&mcu%restart==0){
                // A few encoders pad with zeroes before RSTn. Only allow
                // this for display at a complete restart interval, and
                // still require a restart marker and reset predictors.
                const auto pad=(1u<<bits.left)-1;
                const bool aligned=(bits.value&pad)==pad;
                if(avi1||c.done()||c.data[c.p]==255||!recoverRestart(false))
                    bits.align(display||mode==TiffJpegMode::interchange);
                // AVI1 and some phone encoders append a stuffed fill byte at an
                // aligned restart. Never search for a missing marker.
                if(((avi1&&display&&!extended)||phoneFill)&&c.data.size()-c.p>=4&&
                   c.data[c.p]==255&&!c.data[c.p+1]&&c.data[c.p+2]==255&&c.data[c.p+3]==0xd0+rst)
                    c.p+=2;
                if(c.missingMarker()||(display&&c.data[c.p]!=255))
                    throw ScanDamage("JPEG truncated restart marker");
                const auto marker=c.marker();
                if(marker!=0xd0+rst){
                    // A misnumbered but present RST at a decoded MCU boundary
                    // still resets every predictor. Never search for it or
                    // infer how many intervals a damaged stream has lost.
                    if(!aligned||!display||tiff||extended||engine||ns!=ncomp||marker<0xd0||marker>0xd7)
                        fail("JPEG restart sequence");
                    partial=true;
                    rst=marker-0xd0;
                }
                if(engine)engine->restart();
                rst=(rst+1)&7;
                for(unsigned i=0;i<ns;++i)comp[order[i]].predictor=0;
            }
            for(unsigned i=0;i<ns;++i){
                auto& p=comp[order[i]];
                const unsigned h=interleaved?p.h:1,v=interleaved?p.v:1;
                for(unsigned by=0;by<v;++by)for(unsigned bx=0;bx<h;++bx){
                    Samples block{};
                    if(engine){
                        Progressive raw{};
                        arithmeticBlock(*engine,order[i],raw,0,63,0,0);
                        Block dequant;
                        for(unsigned k=0;k<64;++k)dequant[k]=int(raw[k])*int(quant[p.q][k]);
                        if(wideColour){storeWide(p,dequant,mx*h+bx,my*v+by);continue;}
                        block=idct(dequant);
                    }else if(mcu<resume)block.fill(128);
                    else try{
                        Block local;
#if defined(__APPLE__) && defined(CPV_PIXEL_OPS) && !defined(CPV_JPEG_FORCE_SCALAR)
                        auto& values=pipeline?pipeline->next():local;
#else
                        auto& values=local;
#endif
                        const bool direct=precision==8&&(denominator==1||denominator==8)&&
                            !decode_policy.scalar&&!residual&&sensor.empty();
                        const bool dcOnly=coefficients(bits,p,values,direct);
                        // Consume the entropy prefix for DC prediction but
                        // never transform or allocate off-screen blocks.
                        if(mx<x0)continue;
                        if(wideColour){storeWide(p,values,mx*h+bx,my*v+by);continue;}
                        if(residual){
                            std::uint16_t wide[64];
                            if(precision==12)idct(values,wide,8);
                            else block=idct(values);
                            auto plane=residual->codes.data()+std::size_t(order[i])*width*height;
                            for(unsigned y=0;y<8&&my*8+y<height;++y)
                                for(unsigned x=0;x<8&&mx*8+x<width;++x)
                                    plane[(my*8+y)*width+mx*8+x]=precision==12?wide[8*y+x]:block[8*y+x];
                            continue;
                        }
                        if(!sensor.empty()){
                            idct(values,sensor.data()+std::size_t(my)*8*width+mx*8,width);
                            continue;
                        }
#if defined(__APPLE__) && defined(CPV_PIXEL_OPS) && !defined(CPV_JPEG_FORCE_SCALAR)
                        if(pipeline&&!dcOnly){
                            pipeline->commit(p,mx*h+bx,my*v+by);
                            continue;
                        }
#endif
                        // A first-symbol EOB proves all AC terms are zero.
                        // Only the full and 1/8 kernels use DC/8 directly.
                        // At 1/2 and 1/4 preserve the averaged basis and its
                        // exact rounding, including negative half-way values.
#ifndef CPV_JPEG_FORCE_SCALAR
                        if(denominator==8&&direct){
                            const auto x=(mx-x0)*h+bx, y=(my-y0)*v+by;
                            if(x<p.sw&&y<p.sh)
                                p.plane[std::size_t(y)*p.sw*(p.sharedRow?4:1)+x]=
                                    Byte((std::clamp(values[0],-1024,1016)+1028)>>3);
                            continue;
                        }
                        if(dcOnly&&direct){
                            auto value=Byte((std::clamp(values[0],-1024,1016)+1028)>>3);
                            const auto col=(mx-x0)*h+bx,row=(my-y0)*v+by;
                            if((col+1)*8<=p.sw&&(row+1)*8<=p.sh){
                                // Complete constant blocks need neither an IDCT nor a
                                // temporary raster. Preserve the shared BGRA pitch.
                                const auto pitch=std::size_t(p.sw)*(p.sharedRow?4:1);
                                auto* start=p.plane.data()+row*8*pitch+col*8;
                                for(unsigned j=0;j<8;++j)std::memset(start+j*pitch,value,8);
                                continue;
                            }
                            block.fill(value);
                        }else
#endif
                            block=idct(values);
                    }
                    catch(const ScanDamage&){
                        // A baseline restart resets all DC predictors. Only
                        // bridge to the exact next RST, never another scan.
                        if(!display||extended||!restart||ns!=ncomp||mcu+restart-mcu%restart>=cols*rows)throw;
                        if(!recoverRestart(true))throw;
                        resume=mcu+restart-mcu%restart;
                        block.fill(128);
                    }
                    if(mx>=x0)store(p,block,(mx-x0)*h+bx,(my-y0)*v+by);
                }
            }
            if(display&&ns==ncomp&&mx+1==cols)fullRows=std::min(height,(my+1)*maxv*8);
          }
        }
        if(crop){
            if(partial)fail("JPEG detail damaged");
            width=std::min(width,x1*maxh*8)-x0*maxh*8;
            height=std::min(height,y1*maxv*8)-y0*maxv*8;
            for(unsigned i=0;i<ncomp;++i)comp[i].sequentialDone=true;
            return;
        }
        // A full FF00 fill byte may also precede the EOI after all MCUs.
        if(phoneFill&&c.data.size()-c.p>=4&&c.data[c.p]==255&&!c.data[c.p+1]&&
           c.data[c.p+2]==255&&c.data[c.p+3]==0xd9)c.p+=2;
        // Insta360 X3 appends a final restart even after a short last
        // interval. Accept only the next expected RST immediately before
        // EOI, after decoding every MCU of a complete baseline image.
        if(display&&restart&&!extended&&!arithmetic&&!partial&&ns==ncomp&&
           c.data.size()-c.p>=4&&c.data[c.p]==255&&c.data[c.p+1]==0xd0+rst&&
           c.data[c.p+2]==255&&c.data[c.p+3]==0xd9)c.p+=2;
        // Some COOLPIX files leave non-one fill bits in the final byte.
        // Only discard them after every block of a complete interchange
        // image, immediately before EOI. Ordinary strips remain strict.
        if((tiff&&mode!=TiffJpegMode::interchange)||ns!=ncomp||c.data.size()-c.p<2||c.data[c.p]!=255||c.data[c.p+1]!=0xd9)
            bits.align();
        for(unsigned i=0;i<ns;++i)comp[order[i]].sequentialDone=true;
    }
    Image finishSequential(){
        if(!scans)fail("JPEG missing sequential scans");
        for(unsigned i=0;i<ncomp;++i)
            if(!comp[i].sequentialDone)fail("JPEG missing sequential component");
        if(!sensor.empty()||residual)return {};
        return render();
    }
    static Byte multiply(Byte a,Byte b){
        return static_cast<Byte>((unsigned(a)*b+127)/255);
    }
    Image render(){
        const bool rgb=rgbColor();
        if(wideColour)return renderWide(rgb);
        if(blp&&(ncomp!=4||width!=tiffWidth||height!=tiffHeight))fail("BLP JPEG layout");
        if(ncomp==4&&!tiff&&!blp){
            const bool named=comp[0].id=='C'&&comp[1].id=='M'&&comp[2].id=='Y'&&comp[3].id=='K';
            const bool numbered=display&&jfif&&comp[0].id==1&&comp[1].id==2&&comp[2].id==3&&comp[3].id==4;
            if(adobe!=0&&adobe!=2&&!(adobe==-1&&(named||numbered)))
                fail("JPEG unsupported four-component color layout");
        }
#ifdef CPV_PIXEL_OPS
        CmykIcc ink;
        if(ncomp==4&&!blp){
            if(!tiff)ink=read_cmyk_icc(jpeg_profile(c.data));
            else if(tiffPhoto==5&&tiffInk)ink=*tiffInk;
        }
#endif
        const unsigned outw=outputWidth(),outh=outputHeight();
        const bool shared=comp[0].sharedRow;
        Image out{outw,outh,{}};
        if(shared)out.pixels=std::move(comp[0].plane);
        out.pixels.resize(std::size_t(outw)*outh*4);
        if(ncomp==3&&!rgb){
            // Full-resolution planes are converted directly. Subsampled
            // planes use the existing centered interpolation in small
            // chunks, without adding full-frame allocation.
            constexpr unsigned chunk=256;
            raw::rows(outh,outw,[&](unsigned first,unsigned last){
            std::array<std::array<Byte,chunk>,3> scratch{};
            for(unsigned y=first;y<last;++y){
              // Test before converting the first plane in place. Every tap
              // in both vertical interpolation phases must agree. Never
              // cross the boundary between independent row workers.
              unsigned stop=y+1;
              if(shared&&outw>=512&&!decode_policy.scalar){
                auto equal=[&](unsigned next){
                    auto* l=out.pixels.data()+std::size_t(next-1)*outw*4;
                    if(std::memcmp(l,l+4*outw,outw))return false;
                    for(unsigned i=1;i<3;++i){
                        const auto& p=comp[i];
                        const auto a=axis(next-1,p.v,maxv,p.sh);
                        const auto b=axis(next,p.v,maxv,p.sh);
                        const auto end=b.weight?b.b:b.a;
                        if(end!=a.a){
                            auto* t=p.plane.data()+std::size_t(a.a)*p.sw;
                            if(std::memcmp(t,t+p.sw,std::size_t(end-a.a)*p.sw))return false;
                        }
                    }
                    return true;
                };
                while(stop<last&&equal(stop))++stop;
              }
              for(unsigned end=outw;end;){
                const unsigned x=(end-1)/chunk*chunk;
                const unsigned count=end-x;
                std::array<const Byte*,3> input{};
                for(unsigned i=0;i<3;++i){
                    const auto& p=comp[i];
                    if(p.sharedRow){
                        auto src=out.pixels.data()+std::size_t(y)*outw*4+x;
                        // The output starts at 4*x. Except for the leftmost
                        // chunk it never overlaps the unread luminance.
                        if(x)input[i]=src;
                        else {
                            std::copy_n(src,count,scratch[i].data());
                            input[i]=scratch[i].data();
                        }
                    }else if(p.h==maxh&&p.v==maxv)input[i]=p.plane.data()+std::size_t(y)*p.sw+x;
                    else if(i!=0&&!tiff&&denominator==1&&p.sw<=2&&maxh==2*p.h&&maxv==2*p.v){
                        // Very narrow 4:2:0 chroma rows have no interior samples.
                        // Repeat the source pair on both axes, including odd edges,
                        // to match the narrow-row path in the reference decoder.
                        const auto* row=p.plane.data()+std::size_t(y/2)*p.sw;
                        for(unsigned j=0;j<count;++j)scratch[i][j]=row[(x+j)/2];
                        input[i]=scratch[i].data();
                    }
#ifndef CPV_JPEG_FORCE_SCALAR
                    else if(maxh==2*p.h&&(maxv==p.v||maxv==2*p.v)){
                        // At 2:1 the centered taps are exactly (1,3) or
                        // (3,1). Keep both axes unrounded until the final shift.
                        auto row=y*p.v/maxv;
                        auto other=p.v==maxv?row:(y&1?std::min(row+1,p.sh-1):row?row-1:0);
                        const auto* a=p.plane.data()+std::size_t(row)*p.sw;
                        const auto* b=p.plane.data()+std::size_t(other)*p.sw;
                        chroma::expand(a,b,p.sw,x,count,scratch[i].data());
                        input[i]=scratch[i].data();
                    }
#endif
                    else{
                        for(unsigned j=0;j<count;++j)scratch[i][j]=at(p,x+j,y);
                        input[i]=scratch[i].data();
                    }
                }
                if(tiffStudio){
                    for(unsigned c=0;c<3;++c){
                        for(unsigned j=0;j<count;++j){
                            const double v=input[c][j];
                            scratch[c][j]=sample(c?128+(v-128)*255/224:(v-16)*255/219);
                        }
                        input[c]=scratch[c].data();
                    }
                }
                jpeg_color::convert(input[0],input[1],input[2],out.pixels.data()+(std::size_t(y)*outw+x)*4,count);
                end=x;
              }
              auto* row=out.pixels.data()+std::size_t(y)*outw*4;
              while(y+1<stop){
                  ++y;
                  std::memcpy(out.pixels.data()+std::size_t(y)*outw*4,row,std::size_t(outw)*4);
              }
            }
            });
            return out;
        }
        // CMYK and YCCK are independent by row. Walk backwards within
        // a row to preserve a shared first plane until its final read.
        auto renderRows=[&](unsigned first,unsigned last){
            for(unsigned y=first;y<last;++y){
#ifdef CPV_PIXEL_OPS
                std::uint32_t previous=0;
#endif
                for(unsigned x=outw;x--;){
                    auto* d=out.pixels.data()+(std::size_t(y)*outw+x)*4;
                    auto a=shared?out.pixels[std::size_t(y)*outw*4+x]:at(comp[0],x,y);
                    if(ncomp==1)d[0]=d[1]=d[2]=a;
                    else if(ncomp==4){
                        auto b=at(comp[1],x,y),z=at(comp[2],x,y),k=at(comp[3],x,y);
                        if(mode==TiffJpegMode::rgba){d[0]=z;d[1]=b;d[2]=a;d[3]=k;continue;}
                        if(blp){d[0]=a;d[1]=b;d[2]=z;d[3]=k;continue;}
#ifdef CPV_PIXEL_OPS
                        if(ink){
                            // A run of identical source inks uses the exact
                            // same profile lookup, including the black plane.
                            const auto code=std::uint32_t(a)|(std::uint32_t(b)<<8)|
                                (std::uint32_t(z)<<16)|(std::uint32_t(k)<<24);
                            if(x+1<outw&&code==previous&&!decode_policy.scalar){
                                std::memcpy(d,d+4,4);
                                continue;
                            }
                            previous=code;
                            if(!tiff&&adobe==2){
                                const int cb=int(b)-128,cr=int(z)-128;
                                ink.store(d,sample(a+1.402*cr)/255.,sample(a-.344136*cb-.714136*cr)/255.,
                                          sample(a+1.772*cb)/255.,(255-k)/255.);
                            }else if(!tiff&&adobe==0)
                                ink.store(d,(255-a)/255.,(255-b)/255.,(255-z)/255.,(255-k)/255.);
                            else ink.store(d,a/255.,b/255.,z/255.,k/255.);
                            d[3]=255;continue;
                        }
#endif
                        if(tiff&&tiffPhoto==5){
                            // TIFF Separated uses normal ink amounts, independent of APP14.
                            const auto black=static_cast<Byte>(255-k);
                            d[2]=multiply(static_cast<Byte>(255-a),black);
                            d[1]=multiply(static_cast<Byte>(255-b),black);
                            d[0]=multiply(static_cast<Byte>(255-z),black);
                        }else if(adobe==2){
                            // Adobe YCCK: YCbCr reconstructs non-inverted
                            // CMY; K is stored inverted.
                            const int cb=int(b)-128,cr=int(z)-128;
                            d[2]=multiply(static_cast<Byte>(255-sample(a+1.402*cr)),k);
                            d[1]=multiply(static_cast<Byte>(255-sample(a-0.344136*cb-0.714136*cr)),k);
                            d[0]=multiply(static_cast<Byte>(255-sample(a+1.772*cb)),k);
                        }else if(adobe==0){
                            d[2]=multiply(a,k);d[1]=multiply(b,k);d[0]=multiply(z,k);
                        }else{
                            const auto black=static_cast<Byte>(255-k);
                            d[2]=multiply(static_cast<Byte>(255-a),black);
                            d[1]=multiply(static_cast<Byte>(255-b),black);
                            d[0]=multiply(static_cast<Byte>(255-z),black);
                        }
                    }else{
                        auto b=at(comp[1],x,y),z=at(comp[2],x,y);
                        d[0]=z;d[1]=b;d[2]=a; // RGB, YCbCr handled above
                    }
                    d[3]=255;
                }
            }
        };
        if(ncomp==4&&!blp&&!decode_policy.scalar)raw::rows(outh,outw,renderRows);
        else renderRows(0,outh);
        return out;
    }
    void loadTiffTables(View data){
        if(data.empty())return;
        Cursor t{data};
        if(t.marker()!=0xd8)fail("TIFF JPEG tables SOI");
        loadingTables=true;
        while(!t.done()){
            const auto m=t.marker();
            if(m==0xd9){
                if(!t.done())fail("TIFF JPEG trailing table data");
                loadingTables=false;return;
            }
            auto p=t.segment();
            if(m==0xdb)dqt(p);
            else if(m==0xc4)dht(p);
            else if(m==0xdd||m==0xcc||(m>=0xe0&&m<=0xef)||m==0xfe){}
            else fail("TIFF JPEG invalid tables marker");
        }
        fail("TIFF JPEG missing tables EOI");
    }
    Image run(){
        if(c.marker()!=0xd8)fail("JPEG missing SOI");
        bool emptyDht=false;
        JpegHeaderGaps gaps;
        while(!c.done()){
            if(display && !scans && !gaps.align(c.data,c.p))fail("JPEG expected marker");
            // A broken boundary after a complete scan cannot invalidate
            // the already reconstructed rows. Never search the tail for data.
            if(display&&scans&&c.data[c.p]!=255)
                throw ScanDamage("JPEG missing marker after scan");
            auto m=c.marker();
            if(emptyDht&&m!=0xda)fail("JPEG empty DHT without scan");
            if(m==0xd9){
                if(tiff&&!c.done())fail("TIFF JPEG trailing segment data");
                return progressive?finishProgressive():finishSequential();
            }
            // TEM is a standalone marker with no length field. Tolerate it
            // only in a standalone display header, never in scan data.
            if(display&&!scans&&m==1)continue;
            if(m==0xd8||(m>=0xd0&&m<=0xd7)||m==1)fail("JPEG unexpected marker");
            // An interrupted next scan header or Huffman table leaves
            // the previous, fully decoded progressive pass available.
            if(display&&completeDC&&(m==0xda||m==0xc4)&&c.interruptedSegment()){
                partial=true;
                return finishProgressive();
            }
            // A cut metadata trailer has no effect on a complete scan.
            // Finish routines still require every component to be present.
            if(display&&scans&&(m==0xfe||(m>=0xe0&&m<=0xef))&&c.interruptedSegment()){
                partial=true;
                return progressive?finishProgressive():finishSequential();
            }
            // A zero-length comment immediately followed by another marker
            // has no payload. Never scan through an entropy segment for it.
            if(display&&!scans&&m==0xfe&&c.data.size()-c.p>=4&&
               !c.data[c.p]&&!c.data[c.p+1]&&c.data[c.p+2]==255){c.p+=2;continue;}
            auto p=c.segment();
            if((display||tiff)&&!scans&&!ncomp&&m==0xc3&&p.size()>=6){
                const unsigned bits=p[0],h=p[1]*256u+p[2],w=p[3]*256u+p[4],nc=p[5];
                if((nc!=1&&nc!=3)||p.size()!=6+3*nc||!w||!h||bits<2||bits>16||
                   std::uint64_t(w)*h>budget/(4+2*nc))fail("JPEG lossless geometry");
                if(tiff&&(mode==TiffJpegMode::rgba||w!=tiffWidth||h!=tiffHeight||bits!=tiffDepth||tiffH!=1||tiffV!=1||
                    (nc==1?tiffPhoto>1:tiffPhoto!=2)))fail("TIFF lossless JPEG layout");
                // SOF3 has no IDCT. Decode the full predictive scan before display.
                denominator=1;ncomp=nc;
                for(unsigned i=0;i<nc;++i)comp[i].id=p[6+3*i];
                const bool rgb=nc==3&&rgbColor();
                auto values=raw::lossless_jpeg(c.data,w*nc,h,bits,false,nc,false,0,false,false,false,{.standalone=!tiff});
                const unsigned maximum=(1u<<bits)-1;
                const int centre=1<<(bits-1);
                Image image{w,h,std::vector<Byte>(std::size_t(w)*h*4)};
                auto scale=[&](unsigned v){return Byte((v*255u+maximum/2)/maximum);};
                raw::rows(h,w,[&](unsigned first,unsigned last){
                    auto dst=image.pixels.data()+std::size_t(first)*w*4;
                    auto src=values.data()+std::size_t(first)*w*nc;
                    auto clip=[&](std::int64_t fixed){
                        const auto range=std::int64_t(maximum)*65536;
                        return Byte((std::clamp<std::int64_t>(fixed,0,range)*255+range/2)/range);
                    };
                    for(auto i=std::size_t(first)*w;i<std::size_t(last)*w;++i,dst+=4,src+=nc){
                        if(nc==1)dst[0]=dst[1]=dst[2]=scale(src[0]);
                        else if(rgb){
                            dst[0]=scale(src[2]);dst[1]=scale(src[1]);dst[2]=scale(src[0]);
                        }else{
                            const std::int64_t y=std::int64_t(src[0])*65536,cb=int(src[1])-centre,cr=int(src[2])-centre;
                            dst[0]=clip(y+116130*cb);
                            dst[1]=clip(y-22554*cb-46802*cr);
                            dst[2]=clip(y+91881*cr);
                        }
                        dst[3]=255;
                    }
                });
                return image;
            }
            if(tiff&&((m>=0xe0&&m<=0xef)||m==0xfe))continue;
            if(tiff&&(m==0xc1||m==0xc2))fail("TIFF JPEG nonbaseline frame");
            switch(m){
                case 0xdb:dqt(p);break;
                case 0xc4:
                    seenDht=true;
                    if(progressive&&p.empty())emptyDht=true;
                    else dht(p);
                    break;
                case 0xcc:if(tiff)fail("TIFF arithmetic JPEG");conditioning(p);break;
                case 0xc9:case 0xca:
                    if(tiff)fail("TIFF arithmetic JPEG");
                    arithmetic=true;extended=true;progressive=m==0xca;frame(p);break;
                case 0xdc:
                    // A damaged APP0 marker can carry a complete JFIF
                    // header. A real DNL always follows a scan.
                    if(display&&!scans&&!ncomp&&p.size()==14&&
                       !std::memcmp(p.data(),"JFIF",5)&&!p[12]&&!p[13]){jfif=true;break;}
                    if(!pendingLines||scans!=1||p.size()!=2||256u*p[0]+p[1]!=height)
                        fail("JPEG unexpected DNL");
                    pendingLines=false;
                    break;
                case 0xc0:frame(p);break;
                case 0xc1:extended=true;frame(p);break;
                case 0xc2:progressive=true;frame(p);break;
                case 0xdd:{Cursor s{p};restart=s.word();if(!s.done())fail("JPEG DRI length");break;}
                case 0xda:
                    if(progressive)progressiveScan(p,emptyDht);
                    else sequentialScan(p);
                    if(crop)return finishSequential();
                    emptyDht=false;
                    break;
                case 0xeb:extension(p);break;
                case 0xe0:
                    if(p.size()>=4&&p[0]=='A'&&p[1]=='V'&&p[2]=='I'&&p[3]=='1')avi1=true;
                    if(p.size()>=5&&p[0]=='J'&&p[1]=='F'&&p[2]=='I'&&p[3]=='F'&&p[4]==0)jfif=true;
                    break;
                case 0xee:if(p.size()>=12&&p[0]=='A'&&p[1]=='d'&&p[2]=='o'&&p[3]=='b'&&p[4]=='e')adobe=p[11];break;
                default:if(!(m>=0xe0&&m<=0xef)&&m!=0xfe)fail("JPEG unsupported marker or coding mode");
            }
            // EOF before or inside EOI, or after a complete table
            // between progressive scans.
            if(display&&(m==0xda||(m==0xc4&&completeDC))&&c.missingMarker()){
                partial=true;
                return progressive?finishProgressive():finishSequential();
            }
        }
        fail("JPEG missing scan");
    }
    Image displayImage(){
        display=true;
        try{return run();}
        catch(const ScanDamage&){
            partial=true;
            // A complete DC pass initializes every component. Refinements
            // already received can be used without inventing missing bits.
            if(progressive&&completeDC)return finishProgressive();
            if(progressive||!fullRows||scans!=1)throw;
            // Exclude the entire interrupted MCU row. Clamp interpolation
            // to the last intact chroma sample instead of reading the
            // half-written row or zero-filled rows below it.
            height=fullRows;
            for(unsigned i=0;i<ncomp;++i)planeSize(comp[i]);
            return render();
        }
    }
};
Image ProgressiveJpeg::region(unsigned x,unsigned y,unsigned w,unsigned h,std::stop_token stop)const{
    if(stop.stop_requested()||!w||!h||w>width||h>height||x>width-w||y>height-h)
        fail("JPEG progressive detail bounds");
    // Include a full MCU halo for centered chroma, then trim in display space.
    const unsigned mw=8*maxh,mh=8*maxv;
    const unsigned mx=x<mw?0:x/mw-1,my=y<mh?0:y/mh-1;
    const unsigned left=x-mx*mw,top=y-my*mh;
    Decoder decoder(bytes);
    decoder.width=std::min(width-mx*mw,left+w+mw);
    decoder.height=std::min(height-my*mh,top+h+mh);
    if(std::uint64_t(decoder.width)*decoder.height>budget/8)fail("JPEG progressive detail budget");
    decoder.ncomp=ncomp;decoder.maxh=maxh;decoder.maxv=maxv;decoder.adobe=rgb?0:1;
    for(unsigned i=0;i<ncomp;++i){
        auto& p=decoder.comp[i];const auto& original=coded[i];
        p.h=original.h;p.v=original.v;p.progressiveQuant=original.progressiveQuant;
        decoder.planeSize(p);
    }
    auto im=decoder.finishProgressive(this,mx,my,stop);
    for(unsigned i=0;i<h;++i)
        std::memmove(im.pixels.data()+4ull*i*w,im.pixels.data()+4ull*((top+i)*im.width+left),4ull*w);
    im.width=w;im.height=h;im.pixels.resize(4ull*w*h);
#ifdef CPV_PIXEL_OPS
    manage_jpeg(im,bytes);
#endif
    return im;
}
Image IndexedJpeg::region(unsigned x,unsigned y,unsigned w,unsigned h,std::stop_token stop)const{
    if(stop.stop_requested()||!w||!h||w>width||h>height||x>width-w||y>height-h)
        fail("JPEG detail bounds");
    const unsigned x0=x/mw,y0=y/mh;
    Window region{*this,x0?x0-1:0,y0?y0-1:0,
        std::min((x+w+mw-1)/mw+1,(width+mw-1)/mw),
        std::min((y+h+mh-1)/mh+1,(height+mh-1)/mh),stop};
    Decoder decoder(bytes);
    decoder.display=true;
    decoder.crop=&region;
    auto im=decoder.run();
    const unsigned left=x-region.firstX*mw,top=y-region.firstY*mh;
    if(left+w>im.width||top+h>im.height)fail("JPEG detail size");
    if(left||top||w!=im.width){
        for(unsigned i=0;i<h;++i){
            auto source=im.pixels.data()+4ull*((top+i)*im.width+left);
            auto dest=im.pixels.data()+4ull*i*w;
            if(source!=dest)std::memmove(dest,source,4ull*w);
        }
    }
    im.width=w;im.height=h;
    im.pixels.resize(4ull*w*h);
#ifdef CPV_PIXEL_OPS
    manage_jpeg(im,bytes);
#endif
    return im;
}
}
JpegDisplay open_jpeg_view(std::vector<std::uint8_t>& input,std::shared_ptr<const PhotoDetail>& detail,
                           unsigned reduction){
    detail.reset();
    if(input.size()<4||input.size()>budget||(reduction!=1&&reduction!=2&&reduction!=4&&reduction!=8))
        fail("JPEG display input");
    IndexedJpeg index;
    Decoder decoder(input,reduction);
    decoder.indexing=&index;
    auto im=decoder.composite(decoder.displayImage());
#ifdef CPV_PIXEL_OPS
    manage_jpeg(im,input);
#endif
    if(decoder.retainScans&&!decoder.partial&&!decoder.xt){
        auto saved=std::make_shared<ProgressiveJpeg>();
        saved->width=decoder.width;saved->height=decoder.height;
        saved->ncomp=decoder.ncomp;saved->maxh=decoder.maxh;saved->maxv=decoder.maxv;
        saved->rgb=decoder.rgbColor();
        for(auto& p:decoder.comp)std::vector<Byte>().swap(p.plane);
        saved->coded=std::move(decoder.comp);saved->bytes=std::move(input);
        detail=std::move(saved);
    }else if(!index.rows.empty()&&!decoder.partial&&!decoder.xt&&decoder.scans==1){
        index.width=decoder.width;index.height=decoder.height;
        index.bytes=std::move(input);
        detail=std::make_shared<IndexedJpeg>(std::move(index));
    }
    return {std::move(im),decoder.partial,decoder.denominator};
}
JpegResidual decode_jpeg_residual(View bytes,unsigned width,unsigned height){
    if(!width||!height||bytes.size()>budget)fail("JPEG XT extent");
    Decoder decoder(bytes);
    decoder.expectedWidth=width;decoder.expectedHeight=height;
    JpegResidual residual;
    decoder.residual=&residual;
    decoder.run();
    if(residual.codes.empty())fail("JPEG XT residual data");
    return residual;
}
std::vector<std::uint16_t> decode_jpeg_sensor(std::span<const std::uint8_t> bytes,unsigned width,unsigned height){
    if(!width||!height||width%8||height%8||std::uint64_t(width)*height>budget/4||bytes.size()>budget)
        fail("DNG JPEG dimensions");
    Decoder decoder(bytes);
    decoder.tiffWidth=width;decoder.tiffHeight=height;
    decoder.sensor.resize(std::size_t(width)*height);
    decoder.run();
    return std::move(decoder.sensor);
}
Image decode_blp_jpeg(std::span<const std::uint8_t> bytes,unsigned width,unsigned height){
    if(bytes.size()<4||bytes.size()>budget||bytes[0]!=255||bytes[1]!=0xd8)fail("BLP JPEG input");
    Decoder decoder(bytes);
    decoder.blp=true;decoder.tiffWidth=width;decoder.tiffHeight=height;
    return decoder.run();
}
Image decode_jpeg_xt_base(std::span<const std::uint8_t> bytes){
    if(bytes.size()<4||bytes.size()>budget||bytes[0]!=255||bytes[1]!=216)fail("JPEG XT base");
    return Decoder(bytes).run();
}
Image decode_jpeg(std::span<const std::uint8_t> bytes){
    if(bytes.size()<4||bytes.size()>budget||bytes[0]!=255||bytes[1]!=0xd8)fail("JPEG input");
    Decoder decoder(bytes);
    return decoder.composite(decoder.run());
}
JpegDisplay decode_jpeg_for_display(std::span<const std::uint8_t> bytes,unsigned denominator){
    if(denominator!=1&&denominator!=2&&denominator!=4&&denominator!=8)
        fail("JPEG reduced denominator");
    if(bytes.size()<4||bytes.size()>budget||bytes[0]!=255||bytes[1]!=0xd8)fail("JPEG input");
    Decoder decoder(bytes,denominator);
    auto image=decoder.composite(decoder.displayImage());
#ifdef CPV_PIXEL_OPS
    manage_jpeg(image,bytes);
#endif
    return {std::move(image),decoder.partial,decoder.denominator};
}
Image decode_bmp_jpeg(View bytes,unsigned width,unsigned height){
    if(bytes.size()>budget||!width||!height)fail("BMP JPEG extent");
    Decoder decoder(bytes);
    decoder.expectedWidth=width;decoder.expectedHeight=height;
    return decoder.run();
}
Image decode_jng_jpeg(View bytes,unsigned denominator,unsigned width,unsigned height,
                      unsigned channels,unsigned depth){
    if(bytes.size()<4||bytes.size()>budget||!width||!height||
       !(denominator==1||denominator==2||denominator==4||denominator==8))fail("JNG JPEG extent");
    Decoder decoder(bytes,denominator);
    decoder.expectedWidth=width;decoder.expectedHeight=height;
    decoder.jng12=depth==12;
    auto image=decoder.run();
    if(decoder.precision!=depth||decoder.ncomp!=channels)fail("JNG JPEG header");
#ifdef CPV_PIXEL_OPS
    manage_jpeg(image,bytes);
#endif
    return image;
}
Image decode_jpeg_reduced(std::span<const std::uint8_t> bytes,unsigned denominator,JpegZeroBased layout){
    if(denominator!=1&&denominator!=2&&denominator!=4&&denominator!=8)
        fail("JPEG reduced denominator");
    if(bytes.size()<4||bytes.size()>budget||bytes[0]!=255||bytes[1]!=0xd8)fail("JPEG input");
    Decoder decoder(bytes,denominator);
    decoder.zeroBased=layout;
    auto image=decoder.composite(decoder.run());
#ifdef CPV_PIXEL_OPS
    manage_jpeg(image,bytes);
#endif
    return image;
}
Image decode_jpeg_tiff(std::span<const std::uint8_t> bytes,std::span<const std::uint8_t> tables,
                       unsigned width,unsigned height,unsigned photo,unsigned hsub,unsigned vsub,bool studio,const CmykIcc* ink,unsigned depth,TiffJpegMode mode){
    if(bytes.size()<4||bytes.size()>budget||tables.size()>1024u*1024u)fail("TIFF JPEG input");
    Decoder d(bytes);d.tiff=true;d.tiffWidth=width;d.tiffHeight=height;d.tiffPhoto=photo;
    d.mode=mode;d.tiffDepth=depth;d.tiffInk=ink;d.tiffStudio=studio;d.tiffH=hsub;d.tiffV=vsub;d.loadTiffTables(tables);
    return d.run();
}
}
