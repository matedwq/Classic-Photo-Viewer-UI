#include "asset_pack.hpp"
#include <array>
#include <functional>
#include <queue>
#include <stdexcept>
#include <utility>
namespace cpv::pack {
namespace {
[[noreturn]] void invalid(){throw std::runtime_error("invalid Huffman asset packet");}
struct Node {int left=-1,right=-1,symbol=-1;};
struct BitWriter {
    Bytes& bytes;unsigned bits=0;
    void push(unsigned bit){if(!bits)bytes.push_back(0);bytes.back()|=static_cast<std::uint8_t>(bit<<(7-bits));bits=(bits+1)%8;}
};
struct BitReader{
    View bytes;std::size_t p=0;unsigned bit=0;
    unsigned next(){if(p>=bytes.size())invalid();unsigned v=(bytes[p]>>(7-bit))&1u;if(++bit==8){bit=0;++p;}return v;}
    void finish(){if(bit){if(p>=bytes.size()||(bytes[p]&((1u<<(8-bit))-1u)))invalid();++p;}if(p!=bytes.size())invalid();}
};
}
Bytes encode_huffman(View input){
    if(input.size()>limit)invalid();
    if(input.empty())return {};
    std::array<std::size_t,256> count{};for(auto c:input)++count[c];
    std::vector<Node> nodes;nodes.reserve(511);
    using Item=std::pair<std::size_t,int>;
    std::priority_queue<Item,std::vector<Item>,std::greater<Item>> q;
    for(int s=0;s<256;++s)if(count[s]){q.emplace(count[s],static_cast<int>(nodes.size()));nodes.push_back({-1,-1,s});}
    while(q.size()>1){auto a=q.top();q.pop();auto b=q.top();q.pop();q.emplace(a.first+b.first,static_cast<int>(nodes.size()));nodes.push_back({a.second,b.second,-1});}
    Bytes out,path;std::array<Bytes,256> codes;
    auto visit=[&](auto&& self,int i)->void{
        auto n=nodes[i];if(n.symbol>=0){out.push_back(1);out.push_back(static_cast<std::uint8_t>(n.symbol));codes[n.symbol]=path;return;}
        out.push_back(0);path.push_back(0);self(self,n.left);path.back()=1;self(self,n.right);path.pop_back();
    };
    visit(visit,q.top().second);
    BitWriter w{out};for(auto c:input)for(auto bit:codes[c])w.push(bit);
    return out;
}
Bytes decode_huffman(View input,std::size_t expected){
    if(expected>limit)invalid();
    if(!expected){if(!input.empty())invalid();return {};}
    std::vector<Node> nodes;nodes.reserve(511);std::array<bool,256> seen{};
    std::size_t pos=0;
    auto parse=[&](auto&& self,unsigned depth)->int{
        if(depth>255||nodes.size()>=511||pos>=input.size())invalid();
        int i=static_cast<int>(nodes.size());nodes.emplace_back();
        auto tag=input[pos++];
        if(tag==1){if(pos==input.size())invalid();auto s=input[pos++];if(seen[s])invalid();seen[s]=true;nodes[i].symbol=s;}
        else if(tag==0){auto l=self(self,depth+1);auto r=self(self,depth+1);nodes[i].left=l;nodes[i].right=r;}
        else invalid();
        return i;
    };
    auto root=parse(parse,0);
    BitReader reader{input.subspan(pos)};
    Bytes out;out.reserve(expected);
    while(out.size()<expected){
        auto i=root;while(nodes[i].symbol<0)i=reader.next()?nodes[i].right:nodes[i].left;
        out.push_back(static_cast<std::uint8_t>(nodes[i].symbol));
    }
    reader.finish();return out;
}
Bytes wrap_lzss_huffman(View lzss){
    if(lzss.size()>limit)invalid();
    Bytes out;auto n=static_cast<std::uint32_t>(lzss.size());
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<std::uint8_t>(n>>(8*i)));
    auto h=encode_huffman(lzss);out.insert(out.end(),h.begin(),h.end());return out;
}
Bytes decode_lzss_huffman(View input,std::size_t expected){
    if(input.size()<4||expected>limit)invalid();
    std::size_t n=0;for(unsigned i=0;i<4;++i)n|=std::size_t(input[i])<<(8*i);
    if(n>limit||n>expected+(expected+7)/8)invalid();
    auto lz=decode_huffman(input.subspan(4),n);
    return decode_lzss(lz,expected);
}
}
