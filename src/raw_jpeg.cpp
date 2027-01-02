#include "raw_jpeg.hpp"
#include "raw_parallel.hpp"
#include <array>
#include <bit>
#include <memory>
#include <cstring>
#include <stdexcept>

namespace cpv::raw {
namespace {
using Bytes=std::span<const std::uint8_t>;
void check(bool ok){if(!ok)throw std::runtime_error("Invalid or unsupported lossless JPEG");}
struct Stream {
    Bytes data;
    std::uint64_t cache=0;
    unsigned left=0;
    unsigned byte(){check(!data.empty());auto x=data.front();data=data.subspan(1);return x;}
    unsigned word(){unsigned hi=byte();return (hi<<8)|byte();}
    unsigned marker(){
        check(left<8);
        left=0;
        check(byte()==255);
        unsigned code=byte();
        while(code==255)code=byte();
        return code;
    }
    Stream segment(){
        unsigned n=word()-2;
        check(n<=data.size());
        Stream s{data.first(n)}; data=data.subspan(n);return s;
    }
    unsigned bits(unsigned n){
        while(left<n){
            unsigned b=byte();
            if(b==255)check(byte()==0);
            cache=(cache<<8)|b;left+=8;
        }
        left-=n;
        return unsigned(cache>>left)&((1u<<n)-1);
    }
};
struct Table {
    unsigned first[16]{},end[16]{},base[16]{};
    Bytes values;
    std::array<std::uint16_t,512> quick{};
    void read(Stream& s){
        unsigned code=0,count=0;
        for(unsigned i=0;i<16;++i){
            first[i]=code;base[i]=count;
            unsigned n=s.byte();count+=n;code+=n;
            // Pentax/Ricoh DNGs use complete DC trees, including the all-ones
            // code. The scan is sample-count delimited. Reject oversubscription.
            check(code<=(2u<<i));end[i]=code;code*=2;
        }
        check(count&&count<=256&&s.data.size()>=count);
        values=s.data.first(count);s.data=s.data.subspan(count);
        for(auto v:values)check(v<=16);
        quick.fill(0);
        for(unsigned i=0;i<9;++i){
            for(unsigned k=first[i];k<end[i];++k){
                const unsigned v=values[base[i]+k-first[i]];
                for(unsigned x=k<<(8-i);x<((k+1)<<(8-i));++x)
                    quick[x]=static_cast<std::uint16_t>(((i+1)<<8)|v);
            }
        }
    }
    unsigned symbol(Stream& s)const{
        // Refill four ordinary entropy bytes together. Never prefetch
        // over a stuffed byte, a restart marker or the scan terminator.
        if(s.left<9&&s.data.size()>=4){
            std::uint32_t v;
            std::memcpy(&v,s.data.data(),4);
            if(!((~v-0x01010101u)&v&0x80808080u)){
                if constexpr(std::endian::native==std::endian::little)v=std::byteswap(v);
                s.cache=(s.cache<<32)|v;
                s.left+=32;
                s.data=s.data.subspan(4);
            }
        }
        while(s.left<9&&!s.data.empty()&&s.data.front()!=255){
            s.cache=(s.cache<<8)|s.byte();s.left+=8;
        }
        if(s.left>=9){
            auto entry=quick[(s.cache>>(s.left-9))&511];
            if(entry){s.left-=entry>>8;return entry&255;}
        }
        unsigned code=0;
        for(unsigned i=0;i<16;++i){
            code=code*2+s.bits(1);
            if(code>=end[i])continue;
            return values[base[i]+code-first[i]];
        }
        throw std::runtime_error("Lossless JPEG Huffman code");
    }
    int diff(Stream& s,bool legacy)const{
        unsigned n=symbol(s);
        if(!n)return 0;
        if(n==16&&!legacy)return -32768;
        int v=static_cast<int>(s.bits(n));
        return v<(1<<(n-1))?v+1-(1<<n):v;
    }
};
// Fuse a complete short DC word (prefix, amplitude and sign). Longer
// words and marker-adjacent tails still use the checked scalar reader.
struct Differences {
    std::uint16_t entries[4096];
    explicit Differences(const Table& h){
        for(unsigned i=0;i<4096;++i){
            unsigned prefix=h.quick[i>>3],length=prefix>>8,n=prefix&255;
            unsigned total=length+n;
            if(!prefix||total>12){entries[i]=0;continue;}
            unsigned amplitude=(i>>(12-total))&((1u<<n)-1);
            if(n&&amplitude<(1u<<(n-1)))amplitude+=1-(1u<<n);
            entries[i]=std::uint16_t((total<<12)|(amplitude&4095));
        }
    }
    int get(Stream& bits,const Table& h,bool legacy)const{
        if(bits.left<12&&bits.data.size()>=4){
            std::uint32_t v;
            std::memcpy(&v,bits.data.data(),4);
            // A stuffed FF or scan terminator requires byte-wise input.
            if(!((~v-0x01010101u)&v&0x80808080u)){
                if constexpr(std::endian::native==std::endian::little)v=std::byteswap(v);
                bits.cache=bits.cache<<32|v;
                bits.left+=32;
                bits.data=bits.data.subspan(4);
            }
        }
        if(bits.left>=12){
            unsigned hit=entries[(bits.cache>>(bits.left-12))&4095];
            if(hit){
                bits.left-=hit>>12;
                return int((hit&4095)^2048)-2048;
            }
        }
        return h.diff(bits,legacy);
    }
};
int predict(unsigned mode,int a,int b,int c){
    switch(mode){
    case 1:return a;
    case 2:return b;
    case 3:return c;
    case 4:return a+b-c;
    case 5:return a+((b-c)>>1);
    case 6:return b+((a-c)>>1);
    default:return (a+b)>>1;
    }
}
// A restart begins with independent per-component predictors. Locate
// bounded entropy spans once, without treating a stuffed 0xff as a marker.
// The decoder still checks the exact sample count and consumes each RST.
std::vector<Bytes> restartSpans(Bytes data,unsigned count,ScanEnd end){
    std::vector<Bytes> spans;
    spans.reserve(count);
    while(spans.size()<count){
        auto rest=data;
        for(;;){
            check(!rest.empty());
            auto found=static_cast<const std::uint8_t*>(std::memchr(rest.data(),255,rest.size()));
            check(found&&found+1!=rest.data()+rest.size());
            rest=rest.subspan(std::size_t(found-rest.data())+2);
            if(found[1])break;
        }
        while(!rest.empty()&&data[data.size()-rest.size()-1]==255)rest=rest.subspan(1);
        spans.push_back(data.first(data.size()-rest.size()));
        data=rest;
    }
    check(end.standalone||data.size()<=end.padding);
    return spans;
}
void rgbRow(Stream& bits,std::uint16_t* dst,const std::uint16_t* above,unsigned stride,
            int center,bool average,bool legacy,const Table& red,const Table& green,const Table& blue,
            const Differences& dr,const Differences& dg,const Differences& db){
    const int mask=center*2-1;
    int r=above?above[0]:center,g=above?above[1]:center,b=above?above[2]:center;
    auto triplet=[&](unsigned i){
        dst[i]=std::uint16_t(r=(r+dr.get(bits,red,legacy))&mask);
        dst[i+1]=std::uint16_t(g=(g+dg.get(bits,green,legacy))&mask);
        dst[i+2]=std::uint16_t(b=(b+db.get(bits,blue,legacy))&mask);
    };
    triplet(0);
    if(average&&above){
        for(unsigned i=3;i<stride;i+=3){
            r=(r+above[i])>>1;g=(g+above[i+1])>>1;b=(b+above[i+2])>>1;
            triplet(i);
        }
    }else for(unsigned i=3;i<stride;i+=3)triplet(i);
}
}
std::vector<std::uint16_t> lossless_jpeg(Bytes src,unsigned stride,unsigned rows,unsigned depth,bool legacy,unsigned expected_components,bool sony422,unsigned canonRows,bool leaf,bool reduceRgb,bool kodakPad,ScanEnd end){
    const bool linearRgb=expected_components==3&&!sony422&&!canonRows&&!leaf;
    check(rows&&stride&&std::uint64_t(rows)*stride<=(linearRgb?150u:leaf?112u:64u)*1024*1024&&depth>=2&&depth<=16);
    check(!reduceRgb||(linearRgb&&rows%4==0&&stride%12==0));
    Stream s{src};
    check(s.marker()==0xd8);
    bool sony420=false;
    unsigned components=0,interval=0,width=0;
    std::array<Table,4> dc{};
    unsigned id[4]{},table[4]{};
    for(unsigned segments=0;segments<1024;++segments){
        unsigned marker=s.marker();
        Stream p=s.segment();
        if(marker==0xc4){
            while(!p.data.empty()){
                auto t=p.byte();check(t<4);dc[t].read(p);
            }
        }else if(marker==0xdd){
            interval=p.word();
        }else if(marker==0xc3){
            check(!components&&p.byte()==depth);
            const auto encodedHeight=p.word();
            check(canonRows||encodedHeight==rows);
            width=p.word();components=p.byte();
            if(canonRows){
                check(!sony422&&components==3&&depth==15&&width%2==0&&(canonRows==1||canonRows==2));
                check(encodedHeight%canonRows==0&&std::uint64_t(encodedHeight)*width*(1+canonRows)==std::uint64_t(rows)*stride);
                rows=encodedHeight;
                stride=width*(1+canonRows);
            }else if(sony422)check(components==3&&depth==16&&width%2==0&&width*2==stride);
            else check(components&&components<=4&&width*components==stride);
            check(!expected_components||components==expected_components);
            for(unsigned c=0;c<components;++c){
                id[c]=p.byte();
                for(unsigned k=0;k<c;++k)check(id[c]!=id[k]);
                const auto grid=p.byte();
                if(sony422&&!c&&grid==34){check(rows%2==0);sony420=true;}
                else check(grid==(!c&&canonRows?32+canonRows:sony422&&!c?33u:17u));
                // SOF3 performs no quantization. YI DNG uses selector 1
                // for the second component of its 16-bit lossless tiles.
                auto selector=p.byte();
                check(!selector||(!expected_components&&components==2&&depth==16&&c==1&&selector==1));
            }
        }else if(marker==0xda){
            check(components&&p.byte()==components);
            bool shifted=false;
            for(unsigned c=0;c<components;++c){
                // Some Leaf MOS frames use zero-based SOF and one-based scan IDs.
                auto scanId=p.byte();
                if(!c)shifted=leaf&&components==2&&id[0]==0&&scanId==1;
                check(shifted?(id[c]==c&&scanId==c+1):scanId==id[c]);
                auto t=p.byte();check(!(t&15)&&t<64);
                table[c]=t>>4;check(!dc[table[c]].values.empty());
            }
            unsigned pred=p.byte();check(pred>=1&&pred<=7&&p.byte()==0);
            unsigned shift=p.byte();check(shift<depth&&p.data.empty());
            const int center=1<<(depth-shift-1);
            if(canonRows){
                // One predictive Y chain per encoded row. Chroma has
                // separate predictors. mRAW uses four Y samples per MCU.
                check(!interval&&pred==1&&!shift);
                std::vector<std::uint16_t> result(std::size_t(rows/canonRows)*stride);
                unsigned group=2*canonRows+2;
                for(unsigned y=0;y<rows/canonRows;++y){
                    auto base=result.data()+y*stride;
                    for(unsigned x=0;x<stride;x+=group)for(unsigned k=0;k<group;++k){
                        unsigned c=k+2<group?0:k+3-group;
                        auto dst=base+x+k;
                        int predictor=!c&&(x||k)?dst[k?-1:-3]:x?*(dst-group):y?*(dst-stride):center;
                        int value=predictor+dc[table[c]].diff(s,false);
                        check(unsigned(value)<32768);
                        *dst=static_cast<std::uint16_t>(value);
                    }
                }
                check(s.marker()==0xd9&&s.data.empty());
                return result;
            }
            // For a reduced linear RGB image keep one group of four rows.
            // The previous row remains available across group boundaries.
            std::vector<std::uint16_t> samples(std::size_t(reduceRgb?4:rows)*stride);
            std::vector<std::uint16_t> reduced;
            if(reduceRgb)reduced.resize(std::size_t(rows/4)*(stride/4));
            if(sony422){
                check(!interval&&pred==1&&!shift);
                if(sony420){
                    // Separate Y predictors for the two rows, plus Cb and
                    // Cr. Expand the shared chroma to the same two-pixel
                    // layout as 4:2:2 before applying the color transform.
                    for(unsigned y=0;y<rows;y+=2){
                        auto row=samples.data()+y*stride;
                        int top=y?*(row-2*stride):center;
                        int u=y?*(row+2-2*stride):center;
                        int v=y?*(row+3-2*stride):center;
                        for(unsigned x=0;x<stride;x+=4){
                            for(unsigned j=0;j<2;++j){
                                auto q=row+x+j*stride;
                                int predY=x?q[-3]:j?row[0]:top;
                                q[0]=std::uint16_t(predY+dc[table[0]].diff(s,false));
                                q[1]=std::uint16_t(q[0]+dc[table[0]].diff(s,false));
                            }
                            u=std::uint16_t(u+dc[table[1]].diff(s,false));
                            v=std::uint16_t(v+dc[table[2]].diff(s,false));
                            row[x+2]=row[stride+x+2]=std::uint16_t(u);
                            row[x+3]=row[stride+x+3]=std::uint16_t(v);
                        }
                    }
                    check(s.marker()==0xd9&&s.data.empty());
                    return samples;
                }
                // Each MCU carries Y0, Y1, Cb and Cr. Start each row
                // with the first sample of each plane on the previous row.
                for(unsigned y=0;y<rows;++y){
                    auto row=samples.data()+y*stride;
                    for(unsigned x=0;x<stride;x+=4){
                        for(unsigned c=0;c<4;++c){
                            auto q=row+x+c;
                            int prev=c==1?q[-1]:x?q[c?-4:-3]:y?*(q-stride):center;
                            *q=static_cast<std::uint16_t>(prev+dc[table[c?c-1:0]].diff(s,false));
                        }
                    }
                }
                check(s.marker()==0xd9&&s.data.empty());
                return samples;
            }
            unsigned restarts=0,mcus=0,start=0;
            // Restart intervals in non-hierarchical lossless JPEG span whole rows.
            check(!interval||interval%width==0);
            std::unique_ptr<Differences> fast[4];
            if(stride*std::uint64_t(rows)>=32768&&!decode_policy.scalar&&((components==2&&pred==1)||(components==3&&(pred==1||pred==7)))){
                for(unsigned k=0;k<components;++k){
                    unsigned t=table[k];
                    if(!fast[t])fast[t]=std::make_unique<Differences>(dc[t]);
                }
            }
            if(interval&&components==3&&fast[table[0]]&&!reduceRgb&&
               !decode_policy.serial&&!decode_policy.scalar&&samples.size()>=3000000&&interval/width<rows){
                unsigned lines=interval/width,count=1+(rows-1)/lines;
                auto spans=restartSpans(s.data,count,end);
                raw::rows(count,std::min(lines,rows)*stride,[&](unsigned first,unsigned last){
                    for(unsigned k=first;k<last;++k){
                        Stream bits{spans[k]};
                        auto dst=samples.data()+std::size_t(k)*lines*stride;
                        for(unsigned j=0;j<std::min(lines,rows-k*lines);++j,dst+=stride)
                            rgbRow(bits,dst,j?dst-stride:nullptr,stride,center,pred==7,legacy,
                                   dc[table[0]],dc[table[1]],dc[table[2]],*fast[table[0]],*fast[table[1]],*fast[table[2]]);
                        check(bits.marker()==(k+1<count?0xd0+(k%8):0xd9)&&bits.data.empty());
                    }
                });
                if(shift)for(auto& a:samples)a=std::uint16_t(a<<shift);
                return samples;
            }
            for(unsigned y=0;y<rows;++y){
                if(interval&&mcus==interval){
                    check(s.marker()==0xd0+(restarts++%8));mcus=0;start=y;
                }
                auto row=samples.data()+std::size_t(reduceRgb?y%4:y)*stride;
                auto above=!y?row:reduceRgb&&!(y%4)?samples.data()+3*stride:row-stride;
                if(components==1&&(pred==1||pred==6)){
                    // Folded Bayer scanlines. At each restart the first
                    // line always predicts from the left, even for mode 6.
                    const auto& h=dc[table[0]];
                    const int mask=center*2-1;
                    int last=((y==start?center:above[0])+h.diff(s,legacy))&mask;
                    row[0]=std::uint16_t(last);
                    if(pred==1||y==start){
                        for(unsigned i=1;i<width;++i)
                            row[i]=std::uint16_t(last=(last+h.diff(s,legacy))&mask);
                    }else{
                        for(unsigned i=1;i<width;++i){
                            const int estimate=above[i]+((last-above[i-1])>>1);
                            row[i]=std::uint16_t(last=(estimate+h.diff(s,legacy))&mask);
                        }
                    }
                    mcus+=width;
                }else if(components==2&&pred==1&&fast[table[0]]){
                    // Two interleaved predictor chains. The first pair in
                    // each row comes from above, or from the restart centre.
                    const auto& a=dc[table[0]];const auto& b=dc[table[1]];
                    const auto& da=*fast[table[0]];const auto& db=*fast[table[1]];
                    int left=y==start?center:above[0],right=y==start?center:above[1];
                    for(unsigned i=0;i<stride;i+=2){
                        left=(left+da.get(s,a,legacy))&(2*center-1);
                        right=(right+db.get(s,b,legacy))&(2*center-1);
                        row[i]=std::uint16_t(left);row[i+1]=std::uint16_t(right);
                    }
                    mcus+=width;
                }else if(components==3&&fast[table[0]]){
                    rgbRow(s,row,y==start?nullptr:above,stride,center,pred==7,legacy,
                           dc[table[0]],dc[table[1]],dc[table[2]],*fast[table[0]],*fast[table[1]],*fast[table[2]]);
                    mcus+=width;
                }else for(unsigned x=0;x<width;++x,++mcus){
                    for(unsigned c=0;c<components;++c){
                        auto i=x*components+c;
                        int v=center;
                        if(y==start){if(x)v=row[i-components];}
                        else if(!x)v=above[i];
                        else v=predict(pred,row[i-components],above[i],above[i-components]);
                        v+=dc[table[c]].diff(s,legacy);
                        row[i]=static_cast<std::uint16_t>(v&(center*2-1));
                    }
                }
                if(reduceRgb&&y%4==3){
                    auto dst=reduced.data()+std::size_t(y/4)*(stride/4);
                    for(unsigned i=0;i<stride;i+=12)for(unsigned channel=0;channel<3;++channel){
                        unsigned total=0;
                        for(unsigned j=0;j<4;++j)for(unsigned k=0;k<4;++k)
                            total+=samples[j*stride+i+k*3+channel];
                        *dst++=static_cast<std::uint16_t>(((total<<shift)+8)/16);
                    }
                }
            }
            // DCS 520/560 can leave a single pad byte before EOI.
            // Permit it only after the exact 12-bit two-component scan.
            if(kodakPad&&components==2&&depth==12){
                if(s.left<8&&s.data.size()==3&&(s.data[0]&15)==15)s.data=s.data.subspan(1);
                else if(s.left>=8&&s.left<16&&s.data.size()==2&&(s.cache&15)==15)s.left-=8;
            }
            // A byte-aligned YI tile can have one stuffed all-ones padding
            // byte. Still require exact sample count and the final EOI.
            if(!expected_components&&components==2&&depth==16&&!s.left&&
               s.data.size()==4&&s.data[0]==255&&!s.data[1])s.data=s.data.subspan(2);
            // The entropy scan and EOI must be complete. Bytes following
            // a standalone JPEG (e.g. file padding) are outside its image.
            // A DNG writer can include the final sector in TileByteCounts.
            // Check the actual entropy boundary before accepting any padding.
            check(s.marker()==0xd9&&(end.standalone||s.data.size()<=end.padding));
            if(reduceRgb)return reduced;
            if(shift)for(auto& a:samples)a=static_cast<std::uint16_t>(a<<shift);
            return samples;
        }else if((marker>=0xe0&&marker<=0xef)||marker==0xfe)continue;
        else check(false);
        check(p.data.empty());
    }
    throw std::runtime_error("Lossless JPEG header limit");
}
}
