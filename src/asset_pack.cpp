#include "asset_pack.hpp"
#include "deflate.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
namespace cpv::pack {
namespace {
void bounded(std::size_t size){if(size>limit)throw std::runtime_error("asset size limit");}
[[noreturn]] void invalid(){throw std::runtime_error("invalid asset packet");}
std::size_t run(View b,std::size_t p){
    std::size_t n=1;
    while(n<130&&n<b.size()-p&&b[p+n]==b[p])++n;
    return n;
}
unsigned hash3(View b,std::size_t p){
    return ((unsigned(b[p])*251u+unsigned(b[p+1]))*251u+unsigned(b[p+2]))&65535u;
}
}
Bytes encode_rle(View b){
    bounded(b.size());Bytes out;
    for(std::size_t p=0;p<b.size();){
        auto n=run(b,p);
        if(n>=3){out.push_back(static_cast<std::uint8_t>(128+n-3));out.push_back(b[p]);p+=n;continue;}
        const auto start=p;
        while(p<b.size()&&p-start<128&&run(b,p)<3)++p;
        out.push_back(static_cast<std::uint8_t>(p-start-1));
        out.insert(out.end(),b.begin()+start,b.begin()+p);
    }
    return out;
}
Bytes encode_lzss(View b,unsigned depth){
    bounded(b.size());if(depth==0||depth>4096)throw std::runtime_error("invalid search depth");
    Bytes out;std::vector<int> head(65536,-1),prev(b.size(),-1);
    auto insert=[&](std::size_t p){
        if(b.size()-p<3)return;
        auto h=hash3(b,p);prev[p]=head[h];head[h]=static_cast<int>(p);
    };
    std::size_t p=0;
    while(p<b.size()){
        const auto flag_pos=out.size();out.push_back(0);unsigned flags=0;
        for(unsigned bit=0;bit<8&&p<b.size();++bit){
            std::size_t best=0,dist=0;
            if(b.size()-p>=3){
                int k=head[hash3(b,p)];unsigned tries=0;
                const auto maxlen=std::min<std::size_t>(258,b.size()-p);
                while(k>=0&&tries++<depth){
                    const auto q=static_cast<std::size_t>(k),d=p-q;
                    if(d>65535)break;
                    std::size_t n=0;
                    while(n<maxlen&&b[q+n]==b[p+n])++n;
                    if(n>best){best=n;dist=d;if(n==maxlen)break;}
                    k=prev[q];
                }
            }
            if(best>=4){
                flags|=1u<<bit;
                out.push_back(static_cast<std::uint8_t>(dist));
                out.push_back(static_cast<std::uint8_t>(dist>>8));
                out.push_back(static_cast<std::uint8_t>(best-3));
                for(std::size_t j=0;j<best;++j)insert(p+j);
                p+=best;
            }else{out.push_back(b[p]);insert(p++);}
        }
        out[flag_pos]=static_cast<std::uint8_t>(flags);
    }
    return out;
}
Bytes decode_lzss(View b,std::size_t expected){
    bounded(expected);Bytes out;out.reserve(expected);std::size_t p=0;
        while(p<b.size()&&out.size()<expected){
            const auto flags=b[p++];unsigned bit=0;
            for(;bit<8&&out.size()<expected;++bit){
                if(flags&(1u<<bit)){
                    if(b.size()-p<3)invalid();
                    std::size_t d=std::size_t(b[p])|(std::size_t(b[p+1])<<8),n=std::size_t(b[p+2])+3;p+=3;
                    if(!d||d>out.size()||n>expected-out.size())invalid();
                    for(std::size_t j=0;j<n;++j)out.push_back(out[out.size()-d]);
                }else{if(p==b.size())invalid();out.push_back(b[p++]);}
            }
            if(bit<8&&(unsigned(flags)>>bit)!=0)invalid();
        }
    if(p!=b.size()||out.size()!=expected)invalid();
    return out;
}
Bytes decode(Method method,View b,std::size_t expected){
    bounded(expected);
    if(method==Method::lzss)return decode_lzss(b,expected);
    if(method==Method::deflate)return deflate::inflate_zlib(b,expected);
    if(method==Method::huffman)return decode_huffman(b,expected);
    if(method==Method::lzss_huffman)return decode_lzss_huffman(b,expected);
    if(method==Method::raw){if(b.size()!=expected)invalid();return Bytes(b.begin(),b.end());}
    Bytes out;out.reserve(expected);std::size_t p=0;
    if(method==Method::rle){
        while(p<b.size()&&out.size()<expected){
            const auto control=b[p++];
            const std::size_t n=control<128?std::size_t(control)+1:std::size_t(control)-128+3;
            if(n>expected-out.size())invalid();
            if(control<128){if(n>b.size()-p)invalid();out.insert(out.end(),b.begin()+p,b.begin()+p+n);p+=n;}
            else{if(p==b.size())invalid();out.insert(out.end(),n,b[p++]);}
        }
    }else invalid();
    if(p!=b.size()||out.size()!=expected)invalid();
    return out;
}
}
