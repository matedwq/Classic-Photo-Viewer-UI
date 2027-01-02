#include <cstring>
#include <bit>
#include "decode_policy.hpp"
#ifdef CPV_PIXEL_OPS
#include "pixel_ops.hpp"
#endif
#include "deflate.hpp"
#include <algorithm>
#include "build_architecture.hpp"
#if defined(CPV_ARM64)
#include "arch/arm64/neon.hpp"
#if defined(__APPLE__) && defined(CPV_PIXEL_OPS)
#include "heif_parallel.hpp"
#include <optional>
#define CPV_PNG_PIPELINE
#endif
#else
#include <emmintrin.h>
#endif
#include <array>
#include <queue>
#include <type_traits>
#include <utility>
#include <functional>
#include <stdexcept>
#include <vector>
namespace cpv::deflate {
namespace {
[[noreturn]] void bad(){throw std::runtime_error("invalid or oversized zlib/DEFLATE stream");}
constexpr unsigned lb[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
constexpr unsigned le[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
constexpr unsigned db[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
constexpr unsigned de[]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
constexpr unsigned order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
struct Reader{
    View b;std::size_t p=0;
    unsigned get(unsigned n){if(n>16||p>b.size()*8||n>b.size()*8-p)bad();
        auto pos=p/8;
        if(pos+2<b.size()){
            const unsigned v=b[pos]|(unsigned(b[pos+1])<<8)|(unsigned(b[pos+2])<<16);
            auto shift=p%8;p+=n;return (v>>shift)&((1u<<n)-1);
        }
        unsigned v=0;for(unsigned i=0;i<n;++i,++p)v|=unsigned((b[p/8]>>(p%8))&1u)<<i;
        return v;}
    void align(){p=(p+7)&~std::size_t(7);}
};
struct Writer{
    Bytes b;unsigned bit=0;
    void put(unsigned v,unsigned n){for(unsigned i=0;i<n;++i){if(!bit)b.push_back(0);b.back()|=static_cast<std::uint8_t>(((v>>i)&1u)<<bit);bit=(bit+1)%8;}}
    void code(unsigned v,unsigned n){for(unsigned i=n;i>0;--i)put((v>>(i-1))&1u,1);}
    void align(){bit=0;}
};
struct Tree{
    std::array<unsigned,16> count{},first{},offset{};
    std::vector<unsigned> symbols;
    // Indexed by the next bits in wire order. Reserve zero for long codes.
    // Bits 0..3 hold the prefix length, 4..12 the symbol. For a
    // length/distance pair, keep the extra bit count and base in the
    // same cache line. The next table index then needs no dependent load.
#ifdef CPV_PNG_PIPELINE
    // The Apple scanline reader keeps enough bits for five 11-bit
    // literals in a single load. For matches, cache the total advance and
    // suffix mask so the distance lookup and next refill can start early.
    static constexpr unsigned prefix=11;
    using Entry=std::uint64_t;
#else
    static constexpr unsigned prefix=9;
    using Entry=std::uint32_t;
#endif
    static constexpr unsigned mask=(1u<<prefix)-1;
    std::array<Entry,mask+1> short_codes{};
    unsigned max=0;
    explicit Tree(const std::vector<unsigned>& lengths,bool allowEmpty=false,bool allowSingle=true){
        for(auto n:lengths){if(n>15)bad();if(n){++count[n];max=std::max(max,n);}}
        if(!max){if(!allowEmpty)bad();return;}
        int left=1;unsigned code=0,off=0;
        for(unsigned n=1;n<=15;++n){left=left*2-static_cast<int>(count[n]);if(left<0)bad();code=(code+count[n-1])*2;first[n]=code;offset[n]=off;off+=count[n];}
        if(left && !(allowSingle&&max==1&&off==1))bad();
        symbols.resize(off);auto next=offset;
        for(unsigned s=0;s<lengths.size();++s)if(lengths[s])symbols[next[lengths[s]]++]=s;
        for(unsigned n=1;n<=std::min(max,prefix);++n)for(unsigned j=0;j<count[n];++j){
            unsigned code=first[n]+j,wire=0;
            for(unsigned k=0;k<n;++k)wire=(wire<<1)|((code>>k)&1);
            const auto sym=symbols[offset[n]+j];
            unsigned entry=(sym<<4)|n;
            if(lengths.size()>=257&&sym>=257&&sym<=285)
                entry|=(le[sym-257]<<13)|(lb[sym-257]<<17);
            else if(lengths.size()<=32&&sym<30)
                entry|=(de[sym]<<13)|(db[sym]<<17);
            Entry token=entry;
#ifdef CPV_PNG_PIPELINE
            if(entry>>17){
                auto extra=(entry>>13)&15;
                token|=(Entry(n+extra)<<32)|(Entry((1u<<extra)-1)<<40);
            }
#endif
            for(unsigned k=wire;k<=mask;k+=1u<<n)short_codes[k]=token;
        }
    }
    unsigned read(Reader& r)const{
        const auto pos=r.p/8;
        if(pos+(prefix+6)/8<r.b.size()){
            auto look=unsigned(r.b[pos])|(unsigned(r.b[pos+1])<<8);
            if constexpr(prefix>9)look|=unsigned(r.b[pos+2])<<16;
            if(auto entry=short_codes[(look>>(r.p%8))&mask]){
                r.p+=entry&15;return (entry>>4)&511;
            }
        }
        // A short-code miss with at least 15 available bits starts
        // after the prefix table. Reverse one window instead of fetching each bit.
        if(pos+2<r.b.size()){
            unsigned v=(unsigned(r.b[pos])|(unsigned(r.b[pos+1])<<8)|
                        (unsigned(r.b[pos+2])<<16))>>(r.p%8);
            v=((v&0x5555)<<1)|((v&0xaaaa)>>1);
            v=((v&0x3333)<<2)|((v&0xcccc)>>2);
            v=((v&0x0f0f)<<4)|((v&0xf0f0)>>4);
            v=((v&255)<<8)|(v>>8);
            for(unsigned n=prefix+1;n<=max;++n){
                const unsigned j=(v>>(16-n))-first[n];
                if(j<count[n]){r.p+=n;return symbols[offset[n]+j];}
            }
            bad();
        }
        unsigned code=0;
        for(unsigned n=1;n<=max;++n){code=(code<<1)|r.get(1);if(code>=first[n]&&code-first[n]<count[n])return symbols[offset[n]+code-first[n]];}
        bad();
    }
};
std::vector<unsigned> fixedLit(){std::vector<unsigned> n(288,8);for(unsigned i=144;i<256;++i)n[i]=9;for(unsigned i=256;i<280;++i)n[i]=7;return n;}
void fixedCode(Writer& w,unsigned s){
    if(s<144)w.code(48+s,8);else if(s<256)w.code(400+s-144,9);else if(s<280)w.code(s-256,7);else w.code(192+s-280,8);
}
// Adler-32 over whole scanlines. Within each group of 16 bytes, byte i
// contributes (16-i) times to the second sum. Each reduction spans at most
// 4096 bytes, so both unsigned accumulators fit even for all 0xff input.
#if defined(CPV_PIXEL_OPS) && defined(CPV_ARM64) && defined(_MSC_VER) && !defined(__clang__)
// Keep ARMv8.2 instructions in a non-inlined function. Windows on ARM64
// also runs on CPUs without dot product support.
__declspec(noinline) static void adler_dot(View& chunk,unsigned& a,unsigned& b){
#define CPV_DOT_CHECKSUM
#include "arch/arm64/adler.inc"
#undef CPV_DOT_CHECKSUM
}
#endif
void update_adler(View v,unsigned& a,unsigned& b){
    while(!v.empty()){
        auto chunk=v.first(std::min<std::size_t>(4096,v.size()));
        v=v.subspan(chunk.size());
        if(!decode_policy.scalar&&chunk.size()>=16){
#if defined(CPV_ARM64)
#if defined(CPV_PIXEL_OPS) && defined(_MSC_VER) && !defined(__clang__)
            if(pixel_ops::features().dotprod)adler_dot(chunk,a,b);
            else
#endif
            {
#include "arch/arm64/adler.inc"
            }
#elif !defined(CPV_ICON_HOST)
#ifdef CPV_PIXEL_OPS
            if(chunk.size()>=128 && pixel_ops::features().sse41){
                const auto n=unsigned(chunk.size()&~std::size_t(63));
                pixel_ops::adler_blocks(chunk.data(),n,a,b);
                chunk=chunk.subspan(n);
            }
#endif
            if(chunk.size()>=16){
#include "arch/amd64/adler.inc"
            }
#endif
        }
        for(auto x:chunk){a+=x;b+=a;}
        a%=65521;b%=65521;
    }
}
std::uint32_t adler(View b){
    unsigned a=1,s=0;
    update_adler(b,a,s);
    return (s<<16)|a;
}
template<class Output> void decodeBlock(Reader& r,const Tree& lit,const Tree& dist,Output& out,std::size_t expected,unsigned window){
    for(;;){
        unsigned n,d;
        // One unaligned read covers both short codes and their extra bits
        // (7 + 11 + 5 + 11 + 13 <= 64). Commit only complete tokens.
        const auto startBit=r.p;
        const auto byte=r.p/8;
        std::uint64_t bits=0;
        if(byte+8<=r.b.size()){
            std::memcpy(&bits,r.b.data()+byte,8);
            if constexpr(std::endian::native==std::endian::big)bits=std::byteswap(bits);
            bits>>=r.p%8;
        }
        auto entry=byte+8<=r.b.size()?lit.short_codes[bits&Tree::mask]:0u;
        if(entry){
            const unsigned symbol=(entry>>4)&511;
            unsigned used=entry&15;
            if(symbol<256){
                if(out.size()==expected)bad();
#ifdef CPV_PNG_PIPELINE
                if constexpr(!std::is_same_v<Output,Bytes>){
                    // Reserve at most five bytes in this row. Only the
                    // committed span enters the history and Adler stream.
                    if(out.end-out.pos>=5&&expected-out.size()>=5&&!decode_policy.scalar){
                        auto dst=out.buffer.data()+out.pos;
                        dst[0]=std::uint8_t(symbol);
                        unsigned count=1;
                        for(;count<5;++count){
                            auto token=unsigned(lit.short_codes[(bits>>used)&Tree::mask]);
                            if(!token||token>=4096)break;
                            dst[count]=std::uint8_t(token>>4);
                            used+=token&15;
                        }
                        out.advance(count);
                        r.p+=used;
                        continue;
                    }
                }
#endif
                out.push_back(static_cast<std::uint8_t>(symbol));
                // Reuse the same checked window on literal-heavy streams.
                // A match, end marker or long prefix remains unconsumed.
                for(unsigned j=1;j<5&&out.size()<expected;++j){
                    const unsigned next=unsigned(lit.short_codes[(bits>>used)&Tree::mask]);
                    if(!next||next>=4096)break;
                    out.push_back(static_cast<std::uint8_t>(next>>4));
                    used+=next&15;
                }
                r.p+=used;
                continue;
            }
            if(symbol==256){r.p+=used;return;}
            if(symbol>285)bad();
#ifdef CPV_PNG_PIPELINE
            n=(unsigned(entry)>>17)+(unsigned(bits>>used)&unsigned(entry>>40));
            used=unsigned(entry>>32)&255;
#else
            const unsigned extra=(entry>>13)&15;
            n=(entry>>17)+(unsigned(bits>>used)&((1u<<extra)-1));
            used+=extra;
#endif
            auto code=dist.short_codes[(bits>>used)&Tree::mask];
            r.p+=used;
            if(code){
                if(!(code>>17))bad(); // reserved distance 30 or 31
                used+=code&15;
#ifdef CPV_PNG_PIPELINE
                d=(unsigned(code)>>17)+(unsigned(bits>>used)&unsigned(code>>40));
                r.p+=unsigned(code>>32)&255;
#else
                const unsigned more=(code>>13)&15;
                d=(code>>17)+(unsigned(bits>>used)&((1u<<more)-1));
                r.p+=(code&15)+more;
#endif
            }else{
                d=dist.read(r);if(d>=30)bad();
                d=db[d]+r.get(de[d]);
            }
        }else{
            unsigned s=lit.read(r);
            if(s<256){if(out.size()==expected)bad();out.push_back(static_cast<std::uint8_t>(s));continue;}
            if(s==256)return;
            if(s>285)bad();
            n=lb[s-257]+r.get(le[s-257]);
            d=dist.read(r);if(d>=30)bad();
            d=db[d]+r.get(de[d]);
        }
        // Coalesce identical complete length/distance tokens. The same
        // distance still points at the same periodic history after each
        // copy. Only inspect the 56 bits guaranteed in this block window.
        if(n==258&&byte+8<=r.b.size()&&!decode_policy.scalar){
            const unsigned span=unsigned(r.p-startBit);
            if(span&&span<=28){
                const auto mismatch=(bits^(bits>>span))|(std::uint64_t{1}<<(56-span));
                const unsigned copies=std::countr_zero(mismatch)/span;
                if(copies&&std::size_t(258)*(copies+1)<=expected-out.size()){
                    r.p+=span*copies;
                    n+=258*copies;
#ifdef CPV_PNG_PIPELINE
                    // Extend a periodic run by complete windows of the
                    // same checked match. Keep the normal overlap and
                    // scanline handling in the output sink.
                    if constexpr(!std::is_same_v<Output,Bytes>){
                        const unsigned width=span*(copies+1);
                        if(width>28){
                            const auto mask=(std::uint64_t{1}<<width)-1;
                            const unsigned group=n;
                            while(n<32768&&expected-out.size()-n>=group&&r.p/8+8<=r.b.size()){
                                std::uint64_t more;
                                std::memcpy(&more,r.b.data()+r.p/8,8);
                                if(((bits^(more>>(r.p%8)))&mask)!=0)break;
                                r.p+=width;
                                n+=group;
                            }
                        }
                    }
#endif
                }
            }
        }
        if(d>window||d>out.size()||n>expected-out.size())bad();
        if constexpr(std::is_same_v<Output,Bytes>){
            // 'inflate' reserves the entire checked output. Copy complete
            // non-overlapping runs, doubling the history for short matches.
            const auto start=out.size();
            out.resize(start+n);
            auto* p=out.data()+start;
            if(d==1){std::memset(p,p[-1],n);continue;}
            while(n){
                const auto copy=std::min(d,n);
                std::copy_n(p-d,copy,p);p+=copy;n-=copy;d+=copy;
            }
        }else out.repeat(d,n);
    }
}
template<class Output> void dynamicBlock(Reader& r,Output& out,std::size_t expected,unsigned window){
    unsigned nl=r.get(5)+257,nd=r.get(5)+1,nc=r.get(4)+4;
    if(nl>286||nd>32)bad();
    std::vector<unsigned> cl(19);for(unsigned i=0;i<nc;++i)cl[order[i]]=r.get(3);
    Tree codes(cl,false,false);std::vector<unsigned> all;all.reserve(nl+nd);
    while(all.size()<nl+nd){
        auto s=codes.read(r);if(s<16){all.push_back(s);continue;}
        unsigned n=0,v=0;
        if(s==16){if(all.empty())bad();v=all.back();n=r.get(2)+3;}
        else if(s==17)n=r.get(3)+3;else if(s==18)n=r.get(7)+11;else bad();
        if(n>nl+nd-all.size())bad();all.insert(all.end(),n,v);
    }
    if(!all[256])bad();
    Tree lit(std::vector<unsigned>(all.begin(),all.begin()+nl));
    Tree dist(std::vector<unsigned>(all.begin()+nl,all.end()),true);
    decodeBlock(r,lit,dist,out,expected,window);
}
Bytes stored(View b){
    Writer w;std::size_t p=0;
    do{unsigned n=static_cast<unsigned>(std::min<std::size_t>(65535,b.size()-p));
        w.put(p+n==b.size(),1);w.put(0,2);w.align();w.put(n,16);w.put(n^65535u,16);
        w.b.insert(w.b.end(),b.begin()+p,b.begin()+p+n);p+=n;
    }while(p<b.size());return std::move(w.b);
}
unsigned hash3(View b,std::size_t p){return ((unsigned(b[p])*251u+unsigned(b[p+1]))*251u+b[p+2])&65535u;}
struct Token {unsigned symbol, length=0, distance=0, dist_symbol=0;};
std::vector<Token> tokenize(View b,unsigned depth){
    std::vector<Token> tokens;
    std::vector<int> head(65536,-1),prev(b.size(),-1);
    auto insert=[&](std::size_t p){if(b.size()-p>=3){auto h=hash3(b,p);prev[p]=head[h];head[h]=static_cast<int>(p);}};
    for(std::size_t p=0;p<b.size();){
        std::size_t best=0,dist=0;
        if(b.size()-p>=3){int k=head[hash3(b,p)];unsigned tries=0;auto max=std::min<std::size_t>(258,b.size()-p);
            while(k>=0&&tries++<depth){auto q=static_cast<std::size_t>(k),d=p-q;if(d>32768)break;
                std::size_t n=0;while(n<max&&b[q+n]==b[p+n])++n;
                if(n>best){best=n;dist=d;if(n==max)break;}k=prev[q];
            }
        }
        if(best>=4){
            unsigned l=28;while(lb[l]>best)--l;
            unsigned d=29;while(db[d]>dist)--d;
            tokens.push_back({257+l,static_cast<unsigned>(best),static_cast<unsigned>(dist),d});
            for(std::size_t i=0;i<best;++i)insert(p+i);p+=best;
        }else{tokens.push_back({b[p]});insert(p++);}
    }
    tokens.push_back({256});return tokens;
}
Bytes fixed(const std::vector<Token>& tokens){
    Writer w;w.put(1,1);w.put(1,2);
    for(const auto& t:tokens){
        fixedCode(w,t.symbol);
        if(t.symbol>256){auto l=t.symbol-257,d=t.dist_symbol;w.put(t.length-lb[l],le[l]);w.code(d,5);w.put(t.distance-db[d],de[d]);}
    }
    return std::move(w.b);
}
// Build bounded, complete canonical lengths. Rescale weights only when a
// normal Huffman tree exceeds the RFC limit; equal weights ensure termination.
std::vector<unsigned> lengths(std::vector<std::uint64_t> freq,unsigned maxbits){
    std::size_t active=0;for(auto f:freq)if(f)++active;
    for(std::size_t i=0;active<2&&i<freq.size();++i)if(!freq[i]){freq[i]=1;++active;}
    if(active<2||active>(std::size_t(1)<<maxbits))bad();
    struct Node{int left,right,symbol;};
    for(;;){
        std::vector<Node> nodes;
        using Item=std::pair<std::uint64_t,int>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> q;
        for(unsigned i=0;i<freq.size();++i)if(freq[i]){
            q.emplace(freq[i],static_cast<int>(nodes.size()));nodes.push_back({-1,-1,static_cast<int>(i)});
        }
        while(q.size()>1){
            auto a=q.top();q.pop();auto b=q.top();q.pop();
            q.emplace(a.first+b.first,static_cast<int>(nodes.size()));nodes.push_back({a.second,b.second,-1});
        }
        std::vector<unsigned> result(freq.size());unsigned longest=0;
        auto walk=[&](auto&& self,int i,unsigned depth)->void{
            const auto& n=nodes[i];
            if(n.symbol>=0){result[n.symbol]=depth;longest=std::max(longest,depth);}
            else{self(self,n.left,depth+1);self(self,n.right,depth+1);}
        };
        walk(walk,q.top().second,0);
        if(longest<=maxbits)return result;
        for(auto& f:freq)if(f)f=(f+1)/2;
    }
}
struct Codes{
    std::vector<unsigned> len,code;
    explicit Codes(std::vector<unsigned> lengths):len(std::move(lengths)),code(len.size()){
        std::array<unsigned,16> count{},next{};
        for(auto n:len)if(n)++count[n];
        unsigned c=0;for(unsigned i=1;i<=15;++i){c=(c+count[i-1])*2;next[i]=c;}
        for(std::size_t i=0;i<len.size();++i)if(len[i])code[i]=next[len[i]]++;
    }
    void emit(Writer& w,unsigned symbol)const{if(symbol>=len.size()||!len[symbol])bad();w.code(code[symbol],len[symbol]);}
};
struct Repeat{unsigned symbol,extra,bits;};
std::vector<Repeat> encodeLengths(const std::vector<unsigned>& all){
    std::vector<Repeat> out;
    for(std::size_t p=0;p<all.size();){
        unsigned v=all[p];std::size_t end=p+1;while(end<all.size()&&all[end]==v)++end;
        auto n=end-p;
        if(!v){
            while(n>=11){unsigned k=static_cast<unsigned>(std::min<std::size_t>(138,n));out.push_back({18,k-11,7});n-=k;}
            if(n>=3){unsigned k=static_cast<unsigned>(std::min<std::size_t>(10,n));out.push_back({17,k-3,3});n-=k;}
        }else{
            out.push_back({v,0,0});--n;
            while(n>=3){unsigned k=static_cast<unsigned>(std::min<std::size_t>(6,n));out.push_back({16,k-3,2});n-=k;}
        }
        while(n){out.push_back({v,0,0});--n;}p=end;
    }
    return out;
}
Bytes dynamic(const std::vector<Token>& tokens){
    std::vector<std::uint64_t> lf(286),df(30);
    for(auto t:tokens){++lf[t.symbol];if(t.symbol>256)++df[t.dist_symbol];}
    auto ll=lengths(lf,15),dl=lengths(df,15);
    while(ll.size()>257&&!ll.back())ll.pop_back();
    while(dl.size()>1&&!dl.back())dl.pop_back();
    Codes lit(ll),dist(dl);
    std::vector<unsigned> all=ll;all.insert(all.end(),dl.begin(),dl.end());
    auto repeats=encodeLengths(all);
    std::vector<std::uint64_t> cf(19);for(auto r:repeats)++cf[r.symbol];
    Codes cl(lengths(cf,7));unsigned nc=19;while(nc>4&&!cl.len[order[nc-1]])--nc;
    Writer w;w.put(1,1);w.put(2,2);
    w.put(static_cast<unsigned>(ll.size()-257),5);w.put(static_cast<unsigned>(dl.size()-1),5);w.put(nc-4,4);
    for(unsigned i=0;i<nc;++i)w.put(cl.len[order[i]],3);
    for(auto r:repeats){cl.emit(w,r.symbol);w.put(r.extra,r.bits);}
    for(auto t:tokens){
        lit.emit(w,t.symbol);
        if(t.symbol>256){auto l=t.symbol-257,d=t.dist_symbol;w.put(t.length-lb[l],le[l]);dist.emit(w,d);w.put(t.distance-db[d],de[d]);}
    }
    return std::move(w.b);
}
}
template<class Output> static void inflate_into(View input,std::size_t expected,bool recover,Output& out,bool raw=false,bool member=false,bool bounded=false,bool pdf=false,
        std::size_t inputLimit=pack::limit+pack::limit/4+65536,std::size_t* rawEnd=nullptr,bool ascii85=false){
    if(input.size()<(raw?1u:6u)||input.size()>inputLimit)bad();
    unsigned cmf=raw?120:input[0],flg=raw?1:input[1];
    if((cmf&15)!=8||(cmf>>4)>7||((cmf*256+flg)%31)||(flg&32))bad();
    // Some PDF producers advertise an 8 KiB zlib window but encode
    // longer distances. Accept RFC 1951 distances only for PDF, with
    // the same output bound, history check and mandatory Adler-32.
    unsigned window=pdf?32768u:1u<<((cmf>>4)+8);
    Reader r{raw?input:input.subspan(2,recover?input.size()-2:input.size()-6)};
    try{
    bool final=false;
    while(!final){
        final=r.get(1)!=0;auto type=r.get(2);
        if(type==0){
            r.align();
            unsigned n=r.get(16),inv=r.get(16);
            if((n^65535u)!=inv||n>expected-out.size())bad();
            auto available=std::min<std::size_t>(n,r.b.size()-r.p/8);
            auto bytes=r.b.subspan(r.p/8,available);
            if constexpr(std::is_same_v<Output,Bytes>)out.insert(out.end(),bytes.begin(),bytes.end());
            else out.append(bytes);
            if(available!=n)bad();
            r.p+=8*n;
        }
        else if(type==1){Tree lit(fixedLit()),dist(std::vector<unsigned>(32,5));decodeBlock(r,lit,dist,out,expected,window);}
        else if(type==2)dynamicBlock(r,out,expected,window);
        else bad();
    }
    }catch(const std::runtime_error&){
        if(!recover)throw;
    }
    if(recover)return;
    if(pdf){
        // Keep the actual RFC 1950 checksum position. Some PDF writers
        // emit a complete last ASCII85 group with zero-filled low bytes.
        // Accept only this alignment or a single line ending, never a
        // second member. Validate Adler-32 over the exact member below.
        auto end=6+(r.p+7)/8;
        if(end>input.size())bad();
        auto tail=input.subspan(end);
        bool padded=ascii85 && input.size()%4==0 && tail.size()<=3 &&
            std::all_of(tail.begin(),tail.end(),[](auto c){return c==0;});
        if(!padded&&!tail.empty()&&!(tail.size()==1&&(tail[0]==10||tail[0]==13))&&
           !(tail.size()==2&&tail[0]==13&&tail[1]==10))bad();
    }
    if(raw&&rawEnd){
        *rawEnd=(r.p+7)/8;
        return;
    }
    if(member)input=input.first(6+(r.p+7)/8);
    if((!member&&(r.p+7)/8!=r.b.size())||(!bounded&&out.size()!=expected))bad();
    if(raw)return;
    std::uint32_t checksum=0;for(auto v:input.last(4))checksum=(checksum<<8)|v;
    if constexpr(std::is_same_v<Output,Bytes>){
        if(adler(out)!=checksum)bad();
    }else if(out.checksum()!=checksum)bad();
}
Bytes inflate_zlib_member(View data,std::size_t size){
    if(!size||size>pack::limit)bad();
    Bytes out;out.reserve(size);inflate_into(data,size,false,out,false,true);return out;
}
Bytes inflate_raw(View data,std::size_t size){
    if(!size||size>pack::limit)bad();
    Bytes out;out.reserve(size);inflate_into(data,size,false,out,true);return out;
}
Bytes inflate_camera_member(View data,std::size_t size,bool prefix){
    const std::size_t limit=prefix?(4u<<20):(256u<<20);
    if(!size||size>limit||data.size()>limit)bad();
    Bytes out;
    out.reserve(size);
    inflate_into(data,size,prefix,out,true,false,false,false,limit);
    return out;
}
Bytes inflate_gzip(View data,std::size_t limit){
    if(data.size()<19||data[0]!=31||data[1]!=139||data[2]!=8||(data[3]&224))bad();
    auto crc=[](View v){
        static constexpr auto table=[]{
            std::array<unsigned,256> result{};
            for(unsigned i=0;i<256;i++){
                unsigned value=i;
                for(unsigned n=0;n<8;n++)value=(value>>1)^((0u-(value&1))&0xedb88320u);
                result[i]=value;
            }
            return result;
        }();
        unsigned sum=~0u;
        for(auto byte:v)sum=(sum>>8)^table[(sum^byte)&255];
        return ~sum;
    };
    auto le=[&](std::size_t at,unsigned n){
        if(at>data.size()||n>data.size()-at)bad();
        unsigned v=0;while(n)v=v*256+data[at+--n];return v;
    };
    auto end=data.size()-8;
    std::size_t pos=10;
    if(data[3]&4)pos+=2+le(pos,2);
    for(unsigned bit:{8u,16u})if(data[3]&bit){
        while(pos<end&&data[pos])++pos;
        ++pos;
    }
    if(pos>=end)bad();
    if(data[3]&2){
        if((crc(data.first(pos))&65535u)!=le(pos,2))bad();
        pos+=2;
    }
    auto size=le(end+4,4);
    if(pos>=end||!size||size>limit||size>pack::limit)bad();
    Bytes out;out.reserve(size);
    inflate_into(data.subspan(pos,end-pos),size,false,out,true);
    if(crc(out)!=le(end,4))bad();
    return out;
}
static Bytes inflate(View input,std::size_t expected,bool recover){
    if(expected>pack::limit)bad();
    Bytes out;out.reserve(expected);
    inflate_into(input,expected,recover,out);
    return out;
}
#ifdef CPV_PNG_PIPELINE
// The two slabs alternate between the DEFLATE writer and a single ordered
// reader. Copy only the 32 KiB history at a handoff. The reader validates
// the checksum, reconstructs predictors and feeds the area reducer.
struct RowFlight {
    DecodeLanes lane{2};
    dispatch_group_t group=lane.count()>1?dispatch_group_create():nullptr;
    const std::function<void(View)>& emit;
    const DecodePolicy policy=decode_policy;
    const std::size_t stride;
    Bytes slab;
    std::size_t begin{},end{};
    unsigned a=1,b=0;
    std::exception_ptr error;
    bool* identical;
    RowFlight(const std::function<void(View)>& fn,std::size_t n,bool* same):emit(fn),stride(n),identical(same){}
    void rows(View block,std::size_t first,std::size_t last){
        // Handoff preserves 32 KiB of history, including a complete prior
        // scanline for the widths eligible for comparison. Only this
        // ordered consumer touches the flag and the decoded row buffers.
        if(!identical){
            update_adler(block.subspan(first,last-first),a,b);
            for(auto p=first;p<last;p+=stride)emit(block.subspan(p,stride));
            return;
        }
        // Reuse the checksum of the previous complete filtered scanline.
        // The first row of a slab still checks against its 32 KiB history,
        // but starts a fresh checksum delta.
        unsigned lastA=0,lastB=0;
        for(auto p=first;p<last;p+=stride){
            *identical=p>=stride&&stride<=32768&&block[p]<=1&&
                !std::memcmp(block.data()+p,block.data()+p-stride,stride);
            auto startA=a,startB=b;
            if(*identical&&p!=first){
                constexpr unsigned mod=65521;
                auto delta=(a+mod-lastA)%mod;
                b=(b+b+mod-lastB+unsigned(stride)*delta)%mod;
                a=(a+delta)%mod;
            }else update_adler(block.subspan(p,stride),a,b);
            lastA=startA;lastB=startB;
            emit(block.subspan(p,stride));
        }
    }
    ~RowFlight(){
        if(group){
            dispatch_group_wait(group,DISPATCH_TIME_FOREVER);
            dispatch_release(group);
        }
    }
    void join(){
        dispatch_group_wait(group,DISPATCH_TIME_FOREVER);
        if(error)std::rethrow_exception(error);
    }
    static void drain(void* context) noexcept{
        auto& r=*static_cast<RowFlight*>(context);
        ScopedDecodePolicy scope(r.policy);
        try{
            // One checksum over the complete slab, including filter
            // bytes. Preserve byte order and the 4 KiB overflow bound.
            r.rows(r.slab,r.begin,r.end);
        }catch(...){r.error=std::current_exception();}
    }
    void handoff(Bytes& current,std::size_t first,std::size_t last){
        join();
        std::memcpy(slab.data(),current.data()+last-32768,32768);
        slab.swap(current);
        begin=first;end=last;
        dispatch_group_async_f(group,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),this,drain);
    }
};
#endif
void inflate_zlib_rows(View input,std::size_t stride,std::size_t rows,const std::function<void(View)>& row,
                       [[maybe_unused]] bool allowWorker,bool* identicalToPrevious,Bytes* workspace,bool raw){
    if(identicalToPrevious)*identicalToPrevious=false;
    if(!stride||stride>1024*1024||!rows||rows>513u*1024*1024/stride||!row)bad();
    struct Sink{
        const std::function<void(View)>& emit;
        // The completed scanlines double as LZ history. Move the last
        // 32 KiB only when another complete row would not fit. A match
        // crossing a row may resume after compaction with the same distance.
        // The borrowed storage never carries dictionary state. The logical
        // length and checksum start afresh and bound every back-reference.
        Bytes owned;
        Bytes& buffer;
        std::size_t stride,count{},pos{},end;
        unsigned a=1,b=0;
        unsigned priorA=1,priorB=0;
        bool* identical{};
#ifdef CPV_PNG_PIPELINE
        std::size_t first=0,matchedThrough=0;
        std::optional<RowFlight> flight;
#endif
        Sink(const std::function<void(View)>& fn,std::size_t width,std::size_t total,[[maybe_unused]] bool worker,bool* same,Bytes* storage)
            :emit(fn),buffer(storage?*storage:owned),stride(width),end(width),identical(same){
#ifdef CPV_PNG_PIPELINE
            if(worker&&!decode_policy.scalar&&!decode_policy.serial&&total>=(8u<<20)&&width<=65536){
                flight.emplace(fn,width,same);
                if(flight->group){
                    buffer.resize(32768+524288);
                    flight->slab.resize(buffer.size());
                    return;
                }
                flight.reset();
            }
#endif
            // Wide APNG scanlines reuse this allocation for the full
            // frame. Amortize the 32 KiB history move across more rows.
            buffer.resize(std::min(total,width+(same&&total>=(4u<<20)?393216:131072)));
        }
        std::size_t size()const{return count;}
        void advance(std::size_t n,[[maybe_unused]] bool exactRow=false){
            pos+=n;count+=n;
            if(pos!=end)return;
#ifdef CPV_PNG_PIPELINE
            if(flight){
                if(pos+stride>buffer.size()){
                    flight->handoff(buffer,first,pos);
                    first=pos=32768;
                }
                end=pos+stride;
                return;
            }
#endif
            View line(buffer.data()+pos-stride,stride);
            // An identical scanline adds the same byte sum to A. Its
            // contribution to B changes only by stride times the change
            // in the starting A. Compare every byte, including the filter.
            // Compaction always preserves 32768 bytes of history.
            const auto startA=a,startB=b;
#ifdef CPV_PNG_PIPELINE
            exactRow|=matchedThrough>=count;
#endif
            const bool same=(exactRow||stride>=512)&&stride<=32768&&pos>=2*stride&&!decode_policy.scalar&&
                            (exactRow||!std::memcmp(line.data(),line.data()-stride,stride));
            if(identical)*identical=same;
            if(same){
                constexpr unsigned mod=65521;
                const auto delta=(a+mod-priorA)%mod;
                b=(b+b+mod-priorB+unsigned(stride)*delta)%mod;
                a=(a+delta)%mod;
            }else update_adler(line,a,b);
            priorA=startA;priorB=startB;
            emit(line);
            if(pos+stride>buffer.size()&&pos>32768){
                std::memmove(buffer.data(),buffer.data()+pos-32768,32768);
                pos=32768;
            }
            end=pos+stride;
        }
        void append(View bytes){
            while(!bytes.empty()){
                const auto n=std::min(bytes.size(),end-pos);
                std::copy_n(bytes.data(),n,buffer.data()+pos);
                advance(n);bytes=bytes.subspan(n);
            }
        }
        void push_back(std::uint8_t v){
            buffer[pos]=v;
            advance(1);
        }
        void repeat(unsigned distance,unsigned n){
#ifdef CPV_PNG_PIPELINE
            // Adjacent stride-distance matches can cover a whole scanline
            // even when no individual token is that long. Compare positions
            // in the logical stream so buffer compaction cannot alias them.
            if(distance==stride && (pos+stride==end||matchedThrough==count))
                matchedThrough=count+n;
#endif
            // Avoid a second bounds calculation and split loop for the
            // common in-row match. Preserve the original scanline history.
#ifdef CPV_ARM64
            // A full vector copy is safe when the entire read is already
            // history and the extra bytes stay in the current row. Only n
            // bytes become visible to the checksum and to future matches.
#ifdef CPV_PNG_PIPELINE
            if(n>=128&&n<=end-pos&&!decode_policy.scalar){
                auto* dst=buffer.data()+pos;
                if(n==258&&distance>=258){
                    // The maximum DEFLATE length dominates long repeated
                    // animation rows. Give the compiler a fixed copy size.
                    std::memcpy(dst,dst-distance,258);
                    advance(258,distance==stride&&stride==258);
                    return;
                }
                if(distance==1){std::memset(dst,dst[-1],n);advance(n);return;}
                if(distance>=n){std::memcpy(dst,dst-distance,n);advance(n);return;}
            }
            // Each 16-byte load is in the history available at that step,
            // even for overlapping matches. Never write past the scanline.
            if(((n+15u)&~15u)<=end-pos&&!decode_policy.scalar){
                auto* dst=buffer.data()+pos;
                if(distance>=16){
                    unsigned i=0;
                    // A 64-byte match can issue all four loads together
                    // when none of them depends on this group's stores.
                    if(distance>=64)
                        for(;i+64<=n;i+=64)std::memcpy(dst+i,dst+i-distance,64);
                    for(;i<n;i+=16)vst1q_u8(dst+i,vld1q_u8(dst+i-distance));
                    advance(n);
                    return;
                }
                // Repeat the RGB triple with interleaved stores. Read
                // exactly three history bytes even on the first scanline.
                if(distance==3&&n>=48){
                    const auto rgb=vld1q_dup_u8(dst-3);
                    const auto g=vld1q_dup_u8(dst-2),b=vld1q_dup_u8(dst-1);
                    uint8x16x3_t block;
                    block.val[0]=rgb;block.val[1]=g;block.val[2]=b;
                    unsigned i=0;
                    for(;i+48<=n;i+=48)vst3q_u8(dst+i,block);
                    for(;i<n;++i)dst[i]=*(dst+i-3);
                    advance(n);
                    return;
                }
                // A periodic Sub/Up residual can be shorter than one
                // vector. Read exactly the already emitted period.
                if((distance&(distance-1))==0){
                    uint8x16_t tile;
                    if(distance==1)tile=vdupq_n_u8(dst[-1]);
                    else if(distance==2){
                        std::uint16_t v;std::memcpy(&v,dst-2,2);
                        tile=vreinterpretq_u8_u16(vdupq_n_u16(v));
                    }else if(distance==4){
                        std::uint32_t v;std::memcpy(&v,dst-4,4);
                        tile=vreinterpretq_u8_u32(vdupq_n_u32(v));
                    }else{
                        auto v=vld1_u8(dst-8);
                        tile=vcombine_u8(v,v);
                    }
                    for(unsigned i=0;i<n;i+=16)vst1q_u8(dst+i,tile);
                    advance(n);
                    return;
                }
            }
#else
            if(distance>=16 && n<=16 && end-pos>=16 && !decode_policy.scalar){
                auto* dst=buffer.data()+pos;
                vst1q_u8(dst,vld1q_u8(dst-distance));
                advance(n);
                return;
            }
#endif
#elif defined(CPV_AMD64)
            // DEFLATE uses length 258 for long row copies. Constant-size
            // loads avoid a library call and read only committed history.
            if(n==258&&distance>=258&&end-pos>=258&&!decode_policy.scalar){
                auto* dst=buffer.data()+pos;
                for(unsigned i=0;i<256;i+=64)std::memcpy(dst+i,dst+i-distance,64);
                std::memcpy(dst+256,dst+256-distance,2);
                advance(258);
                return;
            }
            // Keep short matches in registers. Every load ends before
            // the bytes it writes and the extra store stays inside the
            // current row, outside the committed prefix.
            if(distance>=16 && n<=64 && ((n+15u)&~15u)<=end-pos && !decode_policy.scalar){
                auto* dst=buffer.data()+pos;
                for(unsigned i=0;i<n;i+=16)std::memcpy(dst+i,dst+i-distance,16);
                advance(n);
                return;
            }
#endif
            if(distance>=n&&n<=end-pos){
                std::memcpy(buffer.data()+pos,buffer.data()+pos-distance,n);
                advance(n);
                return;
            }
            while(n){
                const auto amount=std::min<std::size_t>(n,end-pos);
                auto* dst=buffer.data()+pos;
#ifdef CPV_PNG_PIPELINE
                // A full distance-stride match proves byte equality including
                // the filter. Still retain the entire 32 KiB history and let
                // advance apply the exact incremental Adler recurrence.
                if(distance==stride&&amount==stride){
                    std::memcpy(dst,dst-distance,stride);
                    advance(stride,true);
                    n-=unsigned(stride);
                    continue;
                }
#endif
                if(distance>=amount)std::memcpy(dst,dst-distance,amount);
                else if(distance==1)std::memset(dst,dst[-1],amount);
                else if(distance==3&&amount>=12){
                    // Repeat an RGB triple without a chain of tiny copies.
                    std::array<std::uint8_t,12> pattern;
                    for(unsigned i=0;i<12;i+=3)std::memcpy(pattern.data()+i,dst-3,3);
                    std::size_t j=0;
                    for(;j+12<=amount;j+=12)std::memcpy(dst+j,pattern.data(),12);
                    if(j<amount)std::memcpy(dst+j,pattern.data(),amount-j);
                }else if(distance==4||distance==2||distance==8){
                    // Short channel periods. Broadcast a full word before
                    // writing, including when a match straddles scanlines.
                    std::uint64_t word;
                    if(distance==4){
                        std::uint32_t p;std::memcpy(&p,dst-4,4);
                        word=p*0x100000001ULL;
                    }else if(distance==2){
                        std::uint16_t p;std::memcpy(&p,dst-2,2);
                        word=p*0x1000100010001ULL;
                    }else std::memcpy(&word,dst-8,8);
                    const std::array<std::uint64_t,2> pair{word,word};
                    std::size_t j=0;
                    for(;j+16<=amount;j+=16)std::memcpy(dst+j,pair.data(),16);
                    if(j<amount)std::memcpy(dst+j,pair.data(),amount-j);
                }else{
                    // Double the available match on each non-overlapping copy.
                    std::size_t valid=distance,left=amount;
                    while(left){
                        const auto step=std::min(valid,left);
                        std::copy_n(dst-valid,step,dst);
                        dst+=step;valid+=step;left-=step;
                    }
                }
                advance(amount);n-=unsigned(amount);
            }
        }
        unsigned checksum(){
#ifdef CPV_PNG_PIPELINE
            if(flight){
                flight->join();
                if(pos>first){
                    // Finish the tail on this thread after the last batch.
                    flight->rows(buffer,first,pos);
                }
                a=flight->a;b=flight->b;
            }
#endif
            return ((b%65521)<<16)|(a%65521);
        }
    } sink{row,stride,stride*rows,allowWorker&&!raw,identicalToPrevious,workspace};
    // CgBI has a raw RFC 1951 stream. It has no Adler trailer to drain
    // the async worker, so emit synchronously with the same size checks.
    inflate_into(input,stride*rows,false,sink,raw);
}
Bytes inflate_zlib(View input,std::size_t expected){return inflate(input,expected,false);}
Bytes inflate_medical(View input,std::size_t limit,std::size_t& consumed){
    return inflate_raw_member(input,limit,consumed);
}
Bytes inflate_raw_member(View input,std::size_t limit,std::size_t& consumed){
    if(limit>pack::limit)bad();
    Bytes out;
    // Most scans expand by less than 2x. Avoid repeatedly reallocating
    // the completed prefix without reserving the full decode ceiling.
    out.reserve(std::min(limit,2*std::min(input.size(),std::size_t(8)<<20)));
    inflate_into(input,limit,false,out,true,false,true,false,pack::limit+pack::limit/4+65536,&consumed);
    return out;
}
Bytes inflate_raw_bounded(View input,std::size_t limit){
    if(limit>pack::limit)bad();
    Bytes out;
    inflate_into(input,limit,false,out,true,false,true);
    return out;
}
Bytes inflate_zlib_bounded(View input,std::size_t limit){
    if(limit>pack::limit)bad();
    Bytes out;
    inflate_into(input,limit,false,out,false,false,true);
    return out;
}
Bytes inflate_pdf_stream(View input,std::size_t limit,bool ascii85){
    if(limit>pack::limit)bad();
    Bytes out;
    inflate_into(input,limit,false,out,false,true,true,true,
                 pack::limit+pack::limit/4+65536,nullptr,ascii85);
    return out;
}
Bytes inflate_raw_prefix(View input,std::size_t limit){
    if(!limit||limit>pack::limit)bad();
    Bytes out;inflate_into(input,limit,true,out,true);
    return out;
}
Bytes inflate_zlib_prefix(View input,std::size_t limit){return inflate(input,limit,true);}
Bytes encode_zlib(View input,unsigned depth,BlockMode mode){
    if(input.size()>pack::limit||!depth||depth>4096)bad();
    Bytes best;
    if(mode==BlockMode::stored)best=stored(input);
    else{
        auto tokens=tokenize(input,depth);
        if(mode==BlockMode::fixed)best=fixed(tokens);
        else if(mode==BlockMode::dynamic)best=dynamic(tokens);
        else if(mode==BlockMode::adaptive){
            best=stored(input);
            auto a=fixed(tokens),b=dynamic(tokens);
            if(a.size()<best.size())best=std::move(a);
            if(b.size()<best.size())best=std::move(b);
        }else bad();
    }
    Bytes out{0x78,0x01};out.insert(out.end(),best.begin(),best.end());
    auto sum=adler(input);for(int shift=24;shift>=0;shift-=8)out.push_back(static_cast<std::uint8_t>(sum>>shift));return out;
}
}
