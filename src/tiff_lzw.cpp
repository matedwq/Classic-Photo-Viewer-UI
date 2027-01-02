#include "tiff_lzw.hpp"
#include <array>
#include <cstring>
#include <stdexcept>

namespace cpv {
static std::vector<std::uint8_t> expand_lzw(std::span<const std::uint8_t> input,std::size_t expected,
                                             bool allowCompleteStrip,bool pdf,bool early,bool prefix=false){
    constexpr std::size_t limit=256u*1024u*1024u;
    auto bad=[](){throw std::runtime_error("invalid or unsupported TIFF");};
    if(!expected||expected>limit||input.size()<2||input.size()>limit)bad();
    constexpr unsigned clear=256,eoi=257,firstFree=258,capacity=4096;
    // The first nine bits must encode Clear. Early TIFF writers packed
    // the codes least-significant bit first and changed width one code later.
    const bool legacy=!pdf&&input[0]==0&&(input[1]&1);
    unsigned width=9,next=firstFree;
    std::size_t pos=0;
    unsigned bits=0;
    std::uint32_t acc=0;
    auto read=[&](){
        while(bits<width){
            if(pos==input.size())bad();
            if(legacy)acc|=unsigned(input[pos++])<<bits;
            else acc=(acc<<8)|input[pos++];
            bits+=8;
        }
        bits-=width;
        if(legacy){
            auto value=acc&((1u<<width)-1);
            acc>>=width;
            return value;
        }
        auto value=acc>>bits;
        acc&=(1u<<bits)-1;
        return value;
    };
    if(read()!=clear)bad();
    // Every dictionary phrase already occurs contiguously in the decoded
    // strip. Keep offsets instead of walking and reversing prefix chains.
    struct Phrase {unsigned offset,length;};
    std::array<Phrase,capacity> table;
    Phrase prev{};
    std::vector<std::uint8_t> out(pdf?0:expected);
    unsigned used=0;
    for(;;){
        // Some strips end immediately after the last phrase with no
        // explicit EOI. Never invent bytes for an incomplete raster.
        if(allowCompleteStrip&&used==expected&&input.size()-pos<=1&&bits+8*(input.size()-pos)<width)return out;
        // A physical EOF may split a code. Never interpret its padding bits.
        if(prefix&&input.size()-pos<=1&&bits+8*(input.size()-pos)<width){
            out.resize(used);return out;
        }
        unsigned code=read();
        if(code==clear){width=9;next=firstFree;prev={};continue;}
        if(code==eoi){
            if((!pdf&&used!=expected)||pos!=input.size())bad();
            return out;
        }
        if(used==expected||code>next||(!prev.length&&code>=256))bad();
        const unsigned begin=used;
        if(code<256){
            if(pdf)out.push_back(static_cast<std::uint8_t>(code));
            else out[used]=static_cast<std::uint8_t>(code);
            ++used;
        }
        else{
            const auto phrase=code==next?prev:table[code];
            if(phrase.length+(code==next)>expected-used)bad();
            if(pdf)out.resize(used+phrase.length+(code==next));
            std::memcpy(out.data()+used,out.data()+phrase.offset,phrase.length);
            used+=phrase.length;
            if(code==next)out[used++]=out[begin];
        }
        if(prev.length&&next<capacity){
            table[next++]={prev.offset,prev.length+1};
            if(width<12&&next==(1u<<width)-unsigned(!legacy&&early))++width;
        }
        prev={begin,used-begin};
    }
}
std::vector<std::uint8_t> recover_tiff_lzw(std::span<const std::uint8_t> input,std::size_t expected){
    return expand_lzw(input,expected,false,false,true,true);
}
std::vector<std::uint8_t> decode_tiff_lzw(std::span<const std::uint8_t> input,std::size_t expected,bool allowCompleteStrip){
    return expand_lzw(input,expected,allowCompleteStrip,false,true);
}
std::vector<std::uint8_t> decode_pdf_lzw(std::span<const std::uint8_t> input,std::size_t limit,bool early){
    return expand_lzw(input,limit,false,true,early);
}
}

namespace cpv {
std::vector<TiffLzwByte> sparse_tiff_lzw(std::span<const std::uint8_t> input,std::uint64_t expected){
    auto bad=[](){throw std::runtime_error("Invalid or dense large TIFF strip");};
    if(!expected||expected>(1ull<<31)||input.size()<3||input.size()>(8u<<20))bad();
    // A phrase names an earlier byte interval. Its nonzero subset is a
    // contiguous slice of the sparse output. Zero runs only advance the
    // logical cursor, including when the next symbol grows a zero phrase.
    struct Phrase {unsigned start,len,first,count;};
    std::array<Phrase,4096> table;
    std::vector<TiffLzwByte> out;
    constexpr unsigned maxBytes=1u<<19;
    auto append=[&](unsigned at,std::uint8_t value){
        if(out.size()>=maxBytes)bad();
        out.push_back({at,value});
    };
    unsigned pos=0,next=258,bits=9,used=0;
    auto code=[&]{
        if(pos+bits>input.size()*8)bad();
        const auto i=pos/8;
        const unsigned word=(unsigned(input[i])<<16)|(unsigned(input[i+1])<<8)|
            (i+2<input.size()?input[i+2]:0);
        const auto v=(word>>(24-bits-pos%8))&((1u<<bits)-1);
        pos+=bits;
        return v;
    };
    if(code()!=256)bad();
    Phrase prev{};
    for(;;){
        auto c=code();
        if(c==257){
            if(used!=expected||(pos+7)/8!=input.size())bad();
            return out;
        }
        if(c==256){next=258;bits=9;prev={};continue;}
        if(c>next||(!prev.len&&c>=258)||used==expected)bad();
        const auto start=used,first=unsigned(out.size());
        if(c<256){
            if(c)append(used,std::uint8_t(c));
            ++used;
        }else{
            const auto part=c==next?prev:table[c];
            if(part.len+unsigned(c==next)>expected-used)bad();
            for(unsigned k=0;k<part.count;++k){
                const auto byte=out[part.first+k];
                append(used+(byte.offset-part.start),byte.value);
            }
            used+=part.len;
            if(c==next){
                if(out.size()>first&&out[first].offset==start)append(used,out[first].value);
                ++used;
            }
        }
        if(prev.len&&next<4096){
            prev.len++;
            prev.count+=first<out.size()&&out[first].offset==start;
            table[next++]=prev;
            if(bits<12&&next==(1u<<bits)-1)++bits;
        }
        prev={start,used-start,first,unsigned(out.size())-first};
    }
}
}
