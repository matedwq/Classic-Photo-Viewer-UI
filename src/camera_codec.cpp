#include "camera_codec.hpp"
#include "raw_parallel.hpp"
#include <cmath>
#include <cstring>

namespace cpv::raw::camera {
namespace {
struct Prefix{
    std::array<unsigned short,4096> lut{};
    void add(unsigned code,unsigned length,unsigned symbol){
        require(length&&length<=12&&code<(1u<<length));
        for(unsigned i=code<<(12-length);i<((code+1)<<(12-length));++i){
            require(!lut[i]);
            lut[i]=static_cast<unsigned short>((length<<8)|symbol);
        }
    }
    void canonical(std::initializer_list<unsigned> counts,std::initializer_list<unsigned> order){
        auto it=order.begin();
        unsigned code=0,length=0;
        for(auto n:counts){
            ++length;code*=2;
            for(unsigned i=0;i<n;++i){require(it!=order.end());add(code++,length,*it++);}
        }
        require(it==order.end());
    }
    int delta(Bits& bits,bool plain=false)const{
        unsigned entry=lut[bits.peek(12)];
        require(entry!=0);
        bits.skip(entry>>8);
        // Panasonic uses a plain bit count, Nikon packs a shift in the high nibble.
        unsigned size=entry&(plain?255:15),shift=plain?0:(entry>>4)&15;
        require(size<=16);
        if(!size)return 0;
        require(shift<=size);
        unsigned magnitude=bits.read(size-shift);
        int value=int(((2*magnitude+1)<<shift)>>1);
        if(value<(1<<(size-1)))value-=(1<<size)-int(!shift);
        return value;
    }
};
void differential(Sensor& s,Bytes bytes,const Prefix& initial,const Prefix& alternate,
                  unsigned split,std::array<int,4> seed,std::span<const std::uint16_t> curve,unsigned masked=0){
    Bits bits(bytes);
    for(unsigned y=0;y<s.height-masked;++y){
        auto& table=split&&y>=split?alternate:initial;
        auto row=s.samples.data()+std::size_t(y)*s.width;
        auto start=seed.data()+2*(y&1);
        int pred[2]{start[0],start[1]};
        for(unsigned x=0;x<s.width;++x){
            int v=pred[x&1]+=table.delta(bits);
            if(x<2)start[x]=v;
            if(curve.empty()){
                require(unsigned(v)<(1u<<s.depth));
                row[x]=static_cast<std::uint16_t>(v);
            }else{
                require(v>=-16&&v<int(curve.size())+16);
                row[x]=curve[std::clamp(v,0,int(curve.size())-1)];
            }
        }
    }
}
}
void pentax(Sensor& s,const Payload& p){
    auto m=p.meta;
    Prefix table;
    if(m.b.empty()){
        table.canonical({0,2,3,1,1,1,1,1,1,2},{3,4,2,5,1,6,0,7,8,9,10,11,12});
    }else{
        unsigned n=(m.word(0)+12)%16;
        require(n>=12&&m.b.size()>=14+3*n);
        for(unsigned i=0;i<n;++i){
            unsigned length=m.b[14+2*n+i];
            require(length<=12);
            table.add(m.word(14+2*i)>>(12-length),length,i);
        }
    }
    differential(s,p.stream,table,table,0,{},{});
}
void nikon(Sensor& s,const Payload& p){
    Data m=p.meta;
    require(m.b.size()>=12);
    const bool high=s.depth==14;
    require(high||s.depth==12);
    Prefix initial,alternate;
    std::vector<std::uint16_t> curve;
    unsigned split=0;
    if(m.b[0]==0x46){
        if(high)initial.canonical({0,1,4,2,2,3,1,2},{7,6,8,5,9,4,10,3,11,12,2,0,1,13,14});
        else initial.canonical({0,1,4,2,3,1,2},{5,4,6,3,7,2,8,1,9,0,10,11,12});
    }else{
        if(m.b[0]!=0x44)unsupported();
        if(high){
            initial.canonical({0,1,4,3,1,1,1,1,1,2},{5,6,4,7,8,3,9,2,1,0,10,11,12,13,14});
            alternate.canonical({0,1,5,1,1,1,1,1,1,1,1,2},{8,0x5c,0x4b,0x3a,0x29,7,6,5,4,3,2,1,0,13,14,0});
        }else{
            initial.canonical({0,1,5,1,1,1,1,1,1,2},{5,4,3,6,2,7,1,0,8,9,11,10,12,0});
            alternate.canonical({0,1,5,1,1,1,1,1,1,2},{0x39,0x5a,0x38,0x27,0x16,5,4,3,2,1,0,11,12,0});
        }
        // DX has a 2110-byte calibration block between its version
        // and the four predictor seeds. Retain the two-byte offset.
        if(m.b[1]==0x58){
            require(!high&&m.b.size()>=2122);
            m.b=m.b.subspan(2110);
        }
        unsigned count=m.word(10),range=1u<<s.depth;
        require(count>=2&&count<=range+1&&m.b.size()>=12+2*count);
        if(p.meta.b[1]==0x20||p.meta.b[1]==0x40){
            if(m.b[1]==0x40)range/=4;
            require(range%(count-1)==0);
            unsigned step=range/(count-1);
            split=m.word(562);
            auto a=m.word(12);
            for(unsigned i=1;i<count;++i){
                auto b=m.word(12+2*i);
                for(unsigned j=0;j<step;++j)
                    curve.push_back(static_cast<std::uint16_t>((a*(step-j)+b*j)/step));
                a=b;
            }
            if(m.b[1]==0x40){
                // The last knot is inclusive. Overflow codes beyond the
                // quarter-range table are stored literally.
                curve.push_back(static_cast<std::uint16_t>(a));
                for(unsigned i=1;i<16;++i)curve.push_back(static_cast<std::uint16_t>(range+i));
            }
        }else for(unsigned i=0;i<count;++i)curve.push_back(static_cast<std::uint16_t>(m.word(12+i*2)));
    }
    std::array<int,4> start{};
    for(unsigned i=0;i<4;++i)start[i]=int(m.word(2+2*i));
    // J1 and V1 have two trailing registration lines outside the active image.
    // Do not entropy-decode these as photosites or use them as predictors.
    unsigned masked=p.version==1&&s.height==2606&&s.width==3904&&s.bottom==2604?2:0;
    differential(s,p.stream,initial,alternate,split,start,curve,masked);
}
void sony(Sensor& s,const Payload& p){
    const unsigned w=s.width;
    if(p.stream.size()!=s.samples.size()){
        if(!p.version||s.height%2)unsupported();
        Bits bits(p.stream);
        int value=0;
        for(unsigned x=w;x-- >0;){
            for(unsigned parity=0;parity<2;++parity)
                for(unsigned y=parity;y<s.height;y+=2){
                    unsigned n=4-bits.read(2);
                    if(n==3&&bits.read(1))n=0;
                    else if(n==4)n+=bits.zeros(13);
                    require(n<=16);
                    if(n){
                        int diff=int(bits.read(n));
                        if(diff<(1<<(n-1)))diff+=1-(1<<n);
                        value+=diff;
                    }
                    require(unsigned(value)<=4095);
                    s.samples[y*w+x]=static_cast<std::uint16_t>(value);
                }
        }
        return;
    }
    if(w%32)unsupported();
    std::array<std::uint16_t,4096> expand{};
    unsigned segment=0;
    for(unsigned i=1;i<expand.size();++i){
        while(segment<4&&i>(p.curve[segment]>>2))++segment;
        expand[i]=static_cast<std::uint16_t>(expand[i-1]+(1u<<segment));
    }
    // Interleaved even and odd columns have independent 16-byte blocks.
    rows(s.height,w,[&](unsigned begin,unsigned end){
        for(unsigned y=begin;y<end;++y){
            for(unsigned x=0;x<w;x+=16){
                auto a=p.stream.data()+y*w+x;
                auto out=s.samples.data()+y*w+(x/32)*32+((x/16)&1);
                std::uint32_t head{};
                std::memcpy(&head,a,4);
                unsigned hi=head&2047,lo=(head>>11)&2047,imax=(head>>22)&15,imin=(head>>26)&15;
                require(hi>=lo&&imax!=imin);
                const unsigned shift=std::max(7u,unsigned(std::bit_width(hi-lo)))-7;
                unsigned bit=30;
                for(unsigned i=0;i<16;++i){
                    unsigned v;
                    if(i==imax)v=hi;
                    else if(i==imin)v=lo;
                    else{
                        unsigned k=bit/8;
                        auto z=unsigned(a[k])|(k<15?unsigned(a[k+1])<<8:0);
                        v=std::min(2047u,lo+(((z>>(bit&7))&127)<<shift));
                        bit+=7;
                    }
                    out[2*i]=expand[v*2];
                }
            }
        }
    });
}
// SRW version 3. Rows are independently aligned to 128 bits, but their
// spatial prediction uses the two preceding rows. The motion code selects
// an even offset or the average of adjacent same-colour predictors.
void samsung3(Sensor& s,const Payload& p){
    auto data=p.stream;
    require(data.size()>=16&&s.width%16==0);
    Data header{data,true};
    if(header.word(2)!=0x5633||((data[1]&15)+1)!=s.depth||header.word(6)!=s.width||header.word(4)!=s.height)
        unsupported();
    auto flags=data[9];
    if(flags!=0&&flags!=5)unsupported();
    auto initial=header.word(12);
    const int peak=(1<<s.depth)-1;
    s.white.fill(peak);
    std::size_t cursor=16;
    std::vector<std::uint8_t> line(3*s.width+128);
    for(unsigned y=0;y<s.height;++y){
        require(cursor<data.size());
        auto n=std::min(line.size(),data.size()-cursor)&~std::size_t(3);
        for(unsigned i=0;i<n;++i)line[i]=data[cursor+(i^3)];
        Bits bits{Bytes(line).first(n)};
        auto row=s.samples.data()+y*s.width;
        std::array<unsigned,4> widths{};
        widths.fill(y<2?7:4);
        unsigned mode=7;
        int scale=0;
        for(unsigned x=0;x<s.width;x+=16){
            if(!(flags&1)&&x%64==0){
                switch(bits.read(2)){
                case 1:scale-=2;break;
                case 2:scale+=2;break;
                case 3:scale=int(bits.read(12));break;
                }
                require(scale>=0&&scale<=4095);
            }
            if(!bits.read(1))mode=bits.read(3);
            require(y>=2||mode==7);
            bool skip=!(flags&4)&&bits.read(1);
            if(!skip){
                auto ops=bits.read(8);
                for(unsigned i=0;i<4;++i){
                    auto op=(ops>>(6-2*i))&3;
                    if(op==3)widths[i]=bits.read(4);
                    else if(op)widths[i]+=op==1?1u:~0u;
                    require(widths[i]<=16);
                }
            }
            for(unsigned i=0;i<16;++i){
                unsigned parity=(i/8)^(y&1);
                unsigned col=x+2*(i%8)+parity;
                int pred;
                if(mode==7)pred=x?row[x-2+parity]:initial;
                else{
                    constexpr int offset[]{-4,-2,-2,0,0,2,4};
                    bool green=i<8;
                    auto ref=row-(green?1:2)*s.width;
                    int pos=int(col)+offset[mode]+(green?((y&1)?-1:1):0);
                    require(pos>=0&&unsigned(pos)<s.width);
                    pred=ref[pos];
                    if(mode==2||mode==4){
                        require(unsigned(pos+2)<s.width);
                        pred=(pred+ref[pos+2]+1)/2;
                    }
                }
                unsigned length=skip?0:widths[i/4];
                int delta=int(bits.read(length));
                if(length&&delta>=(1<<(length-1)))delta-=1<<length;
                row[col]=static_cast<std::uint16_t>(std::clamp(pred+delta*(2*scale+1)+scale,0,peak));
            }
        }
        auto used=n-bits.remaining_whole_bytes();
        cursor+=(used+15)&~std::size_t(15);
    }
    require(cursor==data.size());
}
void samsung(Sensor& s,const Payload& p){
    if(p.packing==32773)return samsung3(s,p);
    if(p.packing==32772){
        Prefix table;
        constexpr unsigned lengths[]{3,3,2,2,4,6,7,8,9,10,10,5,4,4};
        constexpr unsigned symbols[]{4,7,6,5,3,0,9,10,11,12,13,1,8,2};
        unsigned position=0;
        for(unsigned i=0;i<14;++i){
            table.add(position>>(10-lengths[i]),lengths[i],symbols[i]);
            position+=1024>>lengths[i];
        }
        return differential(s,p.stream,table,table,0,{},{});
    }
    if(p.packing!=32770)unsupported();
    require(s.height%2==0&&s.width%2==0&&p.meta.b.size()==4*s.height);
    Data starts{p.meta.b,true};
    std::vector<std::uint8_t> buffer;
    for(unsigned y=0;y<s.height;++y){
        unsigned begin=starts.get(4*y),end=y+1<s.height?starts.get(4*y+4):unsigned(p.stream.size());
        require(begin<end&&end<=p.stream.size()&&end-begin<=4*s.width+128);
        auto input=p.stream.subspan(begin,end-begin);
        require(input.size()%4==0);
        buffer.resize(input.size());
        for(unsigned i=0;i<input.size();++i)buffer[i]=input[i^3];
        Bits bits(buffer);
        auto row=s.samples.data()+y*s.width;
        std::array<unsigned,4> widths;
        widths.fill(y<2?7:4);
        for(unsigned x=0;x<s.width;x+=16){
            auto up=bits.read(1);
            require(!up||y>=2);
            unsigned ops=bits.read(8);
            for(unsigned k=0;k<4;++k){
                auto op=(ops>>(6-k*2))&3;
                if(op==3)widths[k]=bits.read(4);
                else if(op)widths[k]+=op==1?1u:~0u;
                require(widths[k]<=16);
            }
            for(unsigned j=0;j<16;++j){
                unsigned count=widths[j/4],parity=j/8,col=x+2*(j%8)+parity;
                unsigned code=bits.read(count);
                int diff=int(code);
                if(count&&code>=(1u<<(count-1)))diff-=1<<count;
                if(col>=s.width)continue;
                int pred=up?(row-(parity?2:1)*s.width)[col]:x?row[x-2+parity]:128;
                row[col]=static_cast<std::uint16_t>(pred+diff);
            }
        }
    }
    // Samsung codes the two greens in adjacent rows.
    for(unsigned y=0;y<s.height;y+=2)
        for(unsigned x=0;x<s.width;x+=2)
            std::swap(s.samples[y*s.width+x+1],s.samples[(y+1)*s.width+x]);
}
void olympus(Sensor& s,const Payload& p){
    require(p.stream.size()>=8);
    // OM System 14-bit high-resolution captures add one header byte.
    Bits bits(p.stream.subspan(s.white[0]==16383?8:7));
    struct Context{int prev{},bias{},small{};};
    for(unsigned y=0;y<s.height;++y){
        auto row=s.samples.data()+y*s.width;
        Context contexts[2]{};
        for(unsigned x=0;x<s.width;++x){
            auto& ctx=contexts[x&1];
            unsigned extra=ctx.small<3?2:0;
            unsigned n=2+extra;
            while(n<16&&unsigned(ctx.prev)>>(n+extra))++n;
            require(n<=14);
            unsigned prefix=bits.read(3);
            unsigned q=bits.zeros(12);
            if(q==12)q=bits.read(16-n)>>1;
            ctx.prev=int((q<<n)|bits.read(n));
            int diff=ctx.bias+((prefix&4)?-ctx.prev-1:ctx.prev);
            ctx.bias=(3*diff+ctx.bias)>>5;
            ctx.small=ctx.prev>16?0:ctx.small+1;
            int pred=0;
            if(y<2){if(x>=2)pred=row[x-2];}
            else{
                auto above=row-2*s.width;
                pred=above[x];
                if(x>=2){
                    int west=row[x-2],north=above[x],corner=above[x-2];
                    int dx=west-corner,dy=north-corner;
                    if((dx<0&&dy>0)||(dx>0&&dy<0))
                        pred=(std::abs(dx)>32||std::abs(dy)>32)?west+dy:(west+north)>>1;
                    else if(std::abs(dx)>std::abs(dy))pred=west;
                }
            }
            int sample=pred+diff*4+int(prefix&3);
            require(unsigned(sample)<(s.white[0]==16383?16384u:4096u));
            row[x]=static_cast<std::uint16_t>(sample);
        }
    }
}
// RW2 v8 stores separately predicted two-row groups in vertical stripes.
// Within each byte the first bit in the Huffman stream is the low bit.
static void stripes(Sensor& s,const Payload& p){
    const auto& a=p.stripes;
    require(a[0].word(0)==17&&a[1].word(0)==17&&(s.depth==12||s.depth==14||s.depth==16)&&s.height%2==0);
    Prefix table;
    for(unsigned i=0;i<=s.depth;++i){
        require(!a[1].word(2+2*i));
        table.add(a[0].word(4+4*i),a[0].word(2+4*i),i);
    }
    const unsigned columns=a[2].word(0),bands=a[3].b.empty()?1:a[3].word(0);
    require(columns&&columns<=12&&bands&&bands<=12/columns);
    const unsigned count=columns*bands;
    unsigned right=0,top=0,height=0;
    for(unsigned j=4;j<=8;++j)require(a[j].word(0)==count);
    // A stripe origin packs x in the low word and y in the high
    // word. Validate a complete raster of non-overlapping bands before
    // allowing the workers to write into the shared sensor buffer.
    std::array<Bytes,12> stripes{};
    for(unsigned i=0;i<count;++i){
        unsigned x=a[5].word(2+i*4),y=a[5].word(4+i*4);
        unsigned w=a[7].word(2+i*2),h=a[8].word(2+i*2);
        if(right==s.width){top+=height;right=0;}
        if(!right)height=h;
        require(x==right&&w&&w%2==0&&w<=s.width-x&&y==top&&
                h==height&&h&&h%2==0&&h<=s.height-y);
        right+=w;
        require((right==s.width)==((i+1)%columns==0));
        auto offset=a[4].get(2+i*4),length=a[6].get(2+i*4);
        require(offset>=p.header&&length&&length<=std::size_t(w)*h*26);
        const std::size_t end=i+1<count?a[4].get(6+i*4):p.stream.size();
        require(offset<end&&end<=p.stream.size());
        // Some S5 II/S9 bit lengths include up to a word of trailer
        // beyond the next aligned start. Never consume the next stripe.
        const auto size=(std::size_t(length)+7)/8;
        require(size<=end-offset+8);
        stripes[i]=part(p.stream,offset,std::min(size,end-offset));
    }
    require(right==s.width&&top+height==s.height);
    rows(count,s.width*s.height/count,[&](unsigned first,unsigned last){
        for(unsigned i=first;i<last;++i){
            auto source=stripes[i];
            std::vector<std::uint8_t> buf(source.size());
            std::transform(source.begin(),source.end(),buf.begin(),[](unsigned x){
                x=((x&85)<<1)|((x>>1)&85);
                x=((x&51)<<2)|((x>>2)&51);
                return static_cast<std::uint8_t>((x<<4)|(x>>4));
            });
            Bits bits(buf);
            unsigned start=a[5].word(2+i*4),width=a[7].word(2+i*2);
            unsigned row=a[5].word(4+i*4),bottom=row+a[8].word(2+i*2);
            std::array<int,4> seed{};
            for(unsigned y=row;y<bottom;y+=2){
                auto pred=seed;
                auto dst=s.samples.data()+y*s.width+start;
                for(unsigned x=0;x<width;x+=2){
                    for(unsigned c=0;c<4;++c){
                        int v=pred[c]+=table.delta(bits,true);
                        require(unsigned(v)<(1u<<s.depth));
                        dst[x+(c&1)*s.width+(c>>1)]=static_cast<std::uint16_t>(v);
                    }
                    if(!x)seed=pred;
                }
            }
            // The stripe length includes an encoder-dependent trailer.
        }
    });
}
// 3FR uses a JPEG-style header but a word-oriented entropy stream. Each
// pair shares a prefix section and has two independent horizontal predictors.
void hasselblad(Sensor& s,const Payload& p){
    Data file{p.stream};
    require(file.word(0)==0xffd8&&s.width%2==0);
    bool frame=false,table=false,scan=false;
    std::array<std::uint8_t,65536> lengths{},categories{};
    std::size_t pos=2;
    while(!scan){
        require(pos<65536&&file.b.size()>pos&&file.b[pos]==255);
        while(pos<file.b.size()&&file.b[pos]==255)++pos;
        auto marker=file.get(pos++,1);
        unsigned length=file.word(pos);
        require(length>=2);
        Data part_data{part(file.b,pos+2,length-2)};
        pos+=length;
        if(marker==195){
            require(!frame&&length==11&&part_data.get(0,1)==16&&part_data.word(1)==s.height&&
                    part_data.word(3)==s.width&&part_data.get(5,1)==1);
            frame=true;
        }else if(marker==196){
            require(!table&&length>=19&&!part_data.get(0,1));
            unsigned index=17,base=0;
            for(unsigned bits=1;bits<=16;++bits){
                const unsigned step=1u<<(16-bits);
                for(unsigned k=0;k<part_data.b[bits];++k){
                    auto n=part_data.get(index++,1);
                    require(base+step<=65536&&n<=16);
                    std::fill_n(lengths.begin()+base,step,std::uint8_t(bits));
                    std::fill_n(categories.begin()+base,step,std::uint8_t(n));
                    base+=step;
                }
            }
            require(index==part_data.b.size());
            table=true;
        }else if(marker==218){
            require(frame&&table&&length==8&&part_data.get(0,1)==1&&part_data.get(3,1)==8);
            scan=true;
        }else if(marker!=254)unsupported();
    }
    // Most pairs fit in twelve prefix bits. Keep a small combined lookup
    // for the hot path and retain the single-symbol decoder for longer codes.
    std::array<std::uint16_t,4096> pairs{};
    for(unsigned i=0;i<pairs.size();++i){
        unsigned first=i<<4,a=lengths[first];
        if(!a||a>=12)continue;
        unsigned second=(first<<a)&65535,b=lengths[second];
        if(b&&a+b<=12)
            pairs[i]=std::uint16_t(((a+b)<<10)|(categories[first]<<5)|categories[second]);
    }
    std::uint64_t window=0;
    unsigned count=0;
    auto refill=[&](){
        if(count<32&&file.b.size()-pos>=4){
            std::uint32_t word;
            std::memcpy(&word,file.b.data()+pos,4);
            if constexpr(std::endian::native==std::endian::big)word=std::byteswap(word);
            window|=std::uint64_t(word)<<(32-count);
            pos+=4;count+=32;
        }
    };
    auto consume=[&](unsigned n){
        require(count>=n);
        count-=n;window<<=n;
    };
    auto category=[&](){
        refill();
        unsigned key=unsigned(window>>48),len=lengths[key];
        require(len!=0);
        consume(len);
        return unsigned(categories[key]);
    };
    auto extend=[&](unsigned value,unsigned n){
        // In FFF a category-16 all-ones residual resets the bias by half range.
        if(p.version&&n==16&&value==65535)return 32768u;
        // For n == 0 both branches give zero.
        return value-((2*value<(1u<<n))?((1u<<n)-1):0u);
    };
    for(unsigned y=0;y<s.height;++y){
        // The H4D-60 records signed differences around a 256-code pedestal.
        unsigned left=p.version==2?33024:32768,right=left;
        auto dst=s.samples.data()+std::size_t(y)*s.width;
        for(unsigned x=0;x<s.width;x+=2){
            refill();
            unsigned pair=pairs[window>>52],a,b;
            if(pair){
                consume(pair>>10);
                a=(pair>>5)&31;b=pair&31;
            }else{
                a=category();b=category();
            }
            refill();
            unsigned bits=unsigned(window>>32);
            consume(a+b);
            left+=extend((bits>>1)>>(31-a),a);
            right+=extend(((bits<<a)>>1)>>(31-b),b);
            dst[x]=std::uint16_t(left);
            dst[x+1]=std::uint16_t(right);
        }
    }
}
void panasonic(Sensor& s,const Payload& p){
    if(p.version==8)return stripes(s,p);
    if(p.version==7&&s.depth==14){
        // High resolution S5 frames use nine little-endian 14-bit
        // samples per 128-bit word. The final page is padded.
        const auto size=s.samples.size()/9*16;
        require(s.width%9==0&&p.stream.size()>=size&&p.stream.size()-size<=65536);
        rows(s.height,s.width,[&](unsigned begin,unsigned end){
            for(unsigned i=begin*s.width;i<end*s.width;i+=9){
                auto block=p.stream.data()+i/9*16;
                for(unsigned j=0;j<9;++j){
                    const auto bit=j*14,k=bit/8;
                    unsigned word=block[k]+(unsigned(block[k+1])<<8);
                    if(bit%8>2)word+=unsigned(block[k+2])<<16;
                    s.samples[i+j]=std::uint16_t((word>>(bit%8))&16383);
                }
            }
        });
        return;
    }
    if(p.version==5&&(s.depth==14||s.depth==12)){
        // A rotated 16 KiB page holds 1024 independent little-endian
        // blocks. Each carries nine 14-bit or ten 12-bit sensor codes.
        auto decode=[&]<unsigned depth>(){
            constexpr unsigned group=128/depth;
            require(s.width%group==0);
            const auto blocks=s.samples.size()/group;
            const auto pages=(blocks+1023)/1024;
            // The 12-bit G9 can append unused whole pages after the raster.
            require(p.stream.size()%16384==0&&p.stream.size()/16384>=pages&&
                    p.stream.size()/16384-pages<=(depth==12?16u:0u));
            rows(s.height,s.width,[&](unsigned begin,unsigned end){
                for(unsigned i=begin*s.width/group;i<end*s.width/group;++i){
                    auto page=p.stream.data()+(i/1024)*16384;
                    unsigned at=(i*16+8184)&16383;
                    unsigned cache=0,left=0;
                    for(unsigned j=0;j<group;++j){
                        while(left<depth){
                            cache|=unsigned(page[at++&16383])<<left;
                            left+=8;
                        }
                        s.samples[i*group+j]=std::uint16_t(cache&((1u<<depth)-1));
                        cache>>=depth;left-=depth;
                    }
                }
            });
        };
        if(s.depth==12)decode.template operator()<12>();
        else decode.template operator()<14>();
        return;
    }
    if(p.version==6&&(s.depth==14||s.depth==12)){
        const unsigned group=s.depth==14?11:14,residual=s.depth-4;
        require(s.width%group==0);
        require(p.stream.size()==s.samples.size()/group*16);
        rows(s.height,s.width,[&](unsigned begin,unsigned end){
            for(unsigned i=begin*s.width;i<end*s.width;i+=group){
                std::uint8_t block[16];
                std::reverse_copy(p.stream.data()+i/group*16,p.stream.data()+i/group*16+16,block);
                Bits bits(block);
                unsigned pred[2]{},shift=0;
                for(unsigned j=0;j<group;++j){
                    auto& value=pred[j&1];
                    if(j<2)value=bits.read(s.depth);
                    else{
                        if(j%3==2){shift=bits.read(2);if(shift==3)shift=4;}
                        auto base=1u<<(residual-1+shift);
                        value=(value<base||shift==4?0:value-base)+(bits.read(residual)<<shift);
                    }
                    s.samples[i+j]=static_cast<std::uint16_t>(std::clamp(value,15u,(1u<<s.depth)+14)-15);
                }
            }
        });
        return;
    }
    if(p.version!=4||s.width%14)unsupported();
    unsigned blocks=s.width/14;
    require(p.stream.size()>=std::size_t(blocks)*s.height*16);
    rows(s.height,s.width,[&](unsigned begin,unsigned end){
        for(unsigned y=begin;y<end;++y){
            for(unsigned x=0;x<blocks;++x){
                // 16 KiB pages, rotated by 8200 bytes, reverse byte order per block.
                unsigned pos=(y*blocks+x)*16,base=pos&~16383u;
                unsigned index=(pos+(p.header==1?0:8184))&16383;
                std::uint8_t block[16];
                for(unsigned j=0;j<16;++j){
                    auto offset=base+((index+15-j)&16383);
                    require(offset<p.stream.size());
                    block[j]=p.stream[offset];
                }
                Bits bits(block);
                auto dest=s.samples.data()+y*s.width+x*14;
                unsigned last[2]{},shift=0;
                bool active[2]{};
                for(unsigned j=0;j<14;++j){
                    if(j%3==2)shift=4>>(3-bits.read(2));
                    auto& value=last[j&1];
                    auto a=bits.read(8);
                    if(active[j&1]){
                        if(a){
                            value=shift==4||value<(128u<<shift)?value&((1u<<shift)-1):value-(128u<<shift);
                            value+=a<<shift;
                        }
                    }else if(a||j>=12){value=(a<<4)|bits.read(4);active[j&1]=a!=0;}
                    require(value<8192);
                    dest[j]=static_cast<std::uint16_t>(value);
                }
            }
        }
    });
}
}
