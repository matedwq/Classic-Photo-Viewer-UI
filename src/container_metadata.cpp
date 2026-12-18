#include "container_metadata.hpp"
#include "tiff_metadata.hpp"
#include "webp_container.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <stdexcept>
namespace cpv {
namespace {
using B=std::span<const std::uint8_t>;
constexpr std::size_t metadata_limit=16u*1024u*1024u;
bool tag(B b,std::size_t p,std::string_view t){return p<=b.size()&&t.size()<=b.size()-p&&std::memcmp(b.data()+p,t.data(),t.size())==0;}
std::uint32_t be(B b,std::size_t p,unsigned n){
    if(p>b.size()||n>b.size()-p||n>4)throw std::runtime_error("metadata bounds");
    std::uint32_t v=0;for(unsigned i=0;i<n;++i)v=(v<<8)|b[p+i];return v;
}
void tiff(ImageProperties& p,B b,bool allow_prefix){
    if(allow_prefix&&tag(b,0,std::string_view("Exif\0\0",6)))b=b.subspan(6);
    if(b.size()>=8&&b.size()<=metadata_limit)inspect_tiff_metadata(p,b);
}
void jpeg(ImageProperties& p,B b){
    std::optional<B> found;unsigned count=0;std::size_t pos=2;
    for(unsigned markers=0;markers<65536&&pos<b.size();++markers){
        if(b[pos++]!=255)return;
        while(pos<b.size()&&b[pos]==255)++pos;
        if(pos==b.size())return;
        unsigned marker=b[pos++];
        if(marker==0xda||marker==0xd9){if(count==1)tiff(p,*found,false);return;}
        if(marker==0||marker==0xd8)return;
        if(marker==1||(marker>=0xd0&&marker<=0xd7))continue;
        auto n=be(b,pos,2);if(n<2||n>b.size()-pos)return;
        auto data=b.subspan(pos+2,n-2);
        if(marker==0xe1&&tag(data,0,std::string_view("Exif\0\0",6))){++count;found=data.subspan(6);}
        pos+=n;
    }
}
constexpr auto crc_table(){
    std::array<std::uint32_t,256> t{};
    for(unsigned i=0;i<t.size();++i){std::uint32_t x=i;for(unsigned j=0;j<8;++j)x=(x>>1)^((x&1)?0xedb88320u:0);t[i]=x;}
    return t;
}
constexpr auto table=crc_table();
std::uint32_t crc(B b){std::uint32_t v=0xffffffffu;for(auto c:b)v=(v>>8)^table[(v^c)&255];return v^0xffffffffu;}
void png(ImageProperties& p,B b){
    std::optional<B> found;unsigned count=0;std::size_t pos=8;
    for(unsigned chunks=0;chunks<65536&&pos<=b.size()&&b.size()-pos>=12;++chunks){
        auto n=be(b,pos,4);if(n>b.size()-pos-12)return;
        if(tag(b,pos+4,"eXIf")){
            ++count;
            if(n<=metadata_limit&&crc(b.subspan(pos+4,static_cast<std::size_t>(n)+4))==be(b,pos+8+n,4))found=b.subspan(pos+8,n);
        }
        if(tag(b,pos+4,"IEND")){
            if(n==0&&pos+12==b.size()&&count==1&&found)tiff(p,*found,false);
            return;
        }
        pos+=static_cast<std::size_t>(n)+12;
    }
}
}
void inspect_heif_exif(ImageProperties& p,B b,const HeifProperties& graph){
    const HeifItem* selected=nullptr;
    for(const auto& r:graph.references){
        if(r.type!=fourcc('c','d','s','c')||std::find(r.to.begin(),r.to.end(),graph.items.primary_id)==r.to.end())continue;
        auto item=graph.items.find(r.from);
        if(!item||item->type!=fourcc('E','x','i','f'))continue;
        // Multiple descriptions are ambiguous; never merge unrelated cameras.
        if(selected||r.to.size()!=1)return;
        selected=item;
    }
    if(!selected||!selected->located||selected->total_size<12||selected->total_size>metadata_limit)return;
    std::vector<std::uint8_t> data;data.reserve(selected->total_size);
    for(auto e:selected->extents){
        if(e.offset>b.size()||e.size>b.size()-e.offset||e.size>selected->total_size-data.size())return;
        auto part=b.subspan(e.offset,e.size);data.insert(data.end(),part.begin(),part.end());
    }
    if(data.size()!=selected->total_size)return;
    // HEIF ExifItem: 32-bit BE offset relative to immediately after offset.
    auto offset=be(data,0,4);if(offset>data.size()-4)return;
    tiff(p,B(data).subspan(static_cast<std::size_t>(offset)+4),false);
}
void inspect_container_metadata(ImageProperties& p,B b){
    try{
        if(b.size()>=2&&b[0]==255&&b[1]==216)jpeg(p,b);
        else if(tag(b,0,std::string_view("\x89PNG\r\n\x1a\n",8)))png(p,b);
        else if(has_webp_signature(b)){
            auto c=parse_webp_for_display(b);if(c.exif)tiff(p,b.subspan(c.exif->offset,c.exif->size),true);
        }else if(tag(b,4,"ftyp")){
            auto c=parse_bmff(b);
            if((c.heif_brand||c.av1_brand)&&!c.sequence_brand)inspect_heif_exif(p,b,parse_heif_properties(b));
        }
    }catch(const std::runtime_error&){}
}
}
