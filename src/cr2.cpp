#include "cr2.hpp"
#include "raw_jpeg.hpp"
#include <algorithm>
#include <array>
#include <iterator>
#include <utility>
#include <stdexcept>
#include <string_view>

namespace cpv {
namespace {
using Bytes=std::span<const std::uint8_t>;
constexpr std::array<std::uint8_t,12> signature{'I','I',42,0,16,0,0,0,'C','R',2,0};
void check(bool valid){
    if(!valid)throw std::runtime_error("Invalid or unsupported Canon CR2");
}
Bytes part(Bytes b,std::size_t pos,std::size_t n){
    check(pos<=b.size()&&n<=b.size()-pos);
    return b.subspan(pos,n);
}
unsigned le(Bytes b,std::size_t pos,unsigned size=2){
    unsigned x=0;
    auto v=part(b,pos,size);
    for(unsigned i=0;i<size;++i)x|=unsigned(v[i])<<(8*i);
    return x;
}
// CR2 maker-note offsets are relative to the TIFF header. Access only
// the required fields and confine maker data to its declared extent.
struct Directory {
    Bytes file,entries;
    std::size_t begin,end;
    Directory(Bytes b,unsigned offset,unsigned& count,Bytes maker={}):file(b){
        begin=maker.empty()?16:std::size_t(maker.data()-b.data());
        end=maker.empty()?b.size():begin+maker.size();
        check(offset>=begin&&offset<end&&!(offset&1));
        unsigned n=le(file,offset);
        check(n&&n<=4096-count&&end-offset>=6+12*n);
        entries=part(file,offset+2,12*n);
        count+=n;
    }
    Bytes field(unsigned id,unsigned type,unsigned count,bool optional=false)const{
        Bytes result;
        for(std::size_t p=0;p<entries.size();p+=12){
            if(le(entries,p)!=id)continue;
            check(result.empty()&&le(entries,p+2)==type);
            unsigned n=le(entries,p+4,4);
            check(n>0&&n<=1024*1024&&(!count||n==count));
            unsigned size=n*(type==3?2:type==4?4:1);
            if(size<=4)result=entries.subspan(p+8,size);
            else{
                auto off=le(entries,p+8,4);
                check(off>=begin&&off<=end&&size<=end-off);
                result=part(file,off,size);
            }
        }
        check(optional||!result.empty());
        return result;
    }
    unsigned number(unsigned id,unsigned type=4)const{
        return le(field(id,type,1),0,type==3?2:4);
    }
    void text(unsigned id,std::string_view expected)const{
        auto v=field(id,2,static_cast<unsigned>(expected.size()+1));
        check(!v.back()&&std::equal(expected.begin(),expected.end(),v.begin()));
    }
};
struct Profile {
    unsigned id;
    std::string_view model;
    unsigned width,height,depth,components;
    unsigned layout,words,wb;
    unsigned black,white;
    std::array<unsigned,4> phase;
    raw::Matrix matrix;
    bool pairedSlices=false;
};
// Nominal XYZ-to-camera coefficients, checked against the independent
// reference metadata. CFA phases refer to physical sensor (0,0).
constexpr Profile profiles[]{
#include "cr2_profiles.inc"
    {0x80000189,"Canon EOS 350D DIGITAL",3516,2328,12,2,1164,582,25,256,4095,{0,1,1,2},
        {.6018,-.0617,-.0965,-.8645,1.5881,.2975,-.1530,.1719,.7642}},
    {0x80000218,"Canon EOS 5D Mark II",5792,3804,14,4,6,1250,63,1024,15600,{1,2,0,1},
        {.4716,.0603,-.0830,-.7798,1.5474,.2480,-.1496,.1937,.6651}}
};
struct Layout {
    RawInfo info{};
    raw::Sensor sensor;
    unsigned full{},span{},tail{},components{};
    bool paired{};
    Bytes stream;
    explicit Layout(Bytes b){
        check(has_cr2_signature(b)&&b.size()<=256u*1024*1024);
        Directory main(b,16,info.entries),rawDir(b,le(b,12,4),info.entries);
        main.text(271,"Canon");
        Directory exif(b,main.number(34665),info.entries);
        auto note=exif.field(37500,7,0);
        Directory maker(b,static_cast<unsigned>(note.data()-b.data()),info.entries,note);
        auto id=maker.number(16);
        auto name=main.field(272,2,0);
        check(name.back()==0);
        std::string_view text(reinterpret_cast<const char*>(name.data()),name.size()-1);
        auto color=maker.field(0x4001,id<0x80000000?7:3,0);
        const auto layout=le(color,0);
        auto model=std::find_if(std::begin(profiles),std::end(profiles),[&](auto& p){
            return p.id==id&&text==p.model&&layout==p.layout&&color.size()==2*p.words;
        });
        check(model!=std::end(profiles));
        auto dim=maker.field(224,3,17);
        auto& s=sensor;
        s.width=le(dim,2);s.height=le(dim,4);
        check(le(dim,0)==34&&s.width==model->width&&s.height==model->height);
        s.left=s.x=le(dim,10);s.top=s.y=le(dim,12);
        s.right=le(dim,14)+1;s.bottom=le(dim,16)+1;
        check(s.right<=s.width&&s.bottom<=s.height&&s.right>=s.left+2&&s.bottom>=s.top+2);
        s.w=s.right-s.left;s.h=s.bottom-s.top;
        s.orientation=main.number(274,3);
        check(s.orientation>=1&&s.orientation<=8);
        components=model->components;
        s.channels=1;s.bayer=true;s.depth=model->depth;
        for(unsigned i=0;i<4;++i)s.pattern[i]=model->phase[i^(s.x&1)^((s.y&1)*2)];
        s.black={double(model->black)};s.white.fill(model->white);
        auto gain=[&](unsigned i){
            auto v=le(color,2*(model->wb+i));check(v>=64&&v<=16384);return double(v);
        };
        double green=(gain(1)+gain(2))*.5;
        s.camera.neutral={green/gain(0),1.,green/gain(3)};
        s.camera.matrix=true;s.camera.color[0]=model->matrix;
        check(rawDir.number(259,3)==6);
        auto kind=rawDir.field(50885,4,1,true);
        check(kind.empty()||le(kind,0,4)==1);
        auto slices=rawDir.field(50752,3,3,id==0x80000174); // EOS-1D Mark II has no slice tag.
        if(slices.empty())tail=s.width;
        else {full=le(slices,0);span=le(slices,2);tail=le(slices,4);}
        check(full<=32&&(!full||span)&&tail&&span%model->components==0&&tail%model->components==0);
        check(full*span+tail==s.width);
        paired=components==4&&(!full||model->pairedSlices);
        stream=part(b,rawDir.number(273),rawDir.number(279));
        check(stream.size()>=4&&stream[0]==255&&stream[1]==216&&stream[stream.size()-2]==255&&stream.back()==217);
        info.width=s.width;info.height=s.height;info.depth=s.depth;info.channels=1;info.bayer=true;
        info.compression=7;info.orientation=s.orientation;info.crop_width=s.w;info.crop_height=s.h;
        info.work_pixels=std::uint64_t(s.width)*s.height;
        // The optional embedded JPEG is for shell thumbnails only.
        try{
            if(main.number(259,3)==6){
                info.preview_width=main.number(256,3);info.preview_height=main.number(257,3);
                info.preview_orientation=s.orientation;
                info.preview=part(b,main.number(273),main.number(279));
            }
        }catch(const std::runtime_error&){info.preview={};}
    }
    raw::Sensor decode(){
        auto& s=sensor;
        // Dual-row SOF3 frames store two consecutive sensor lines per scanline.
        check(!paired||s.height%2==0);
        auto data=raw::lossless_jpeg(stream,s.width*(paired?2:1),s.height/(paired?2:1),s.depth,false,components);
        if(!full){s.samples=std::move(data);return std::move(s);}
        // Canon concatenates full-height vertical strips *after* SOF3
        // prediction. Decode once in stream order, then undo the slicing.
        s.samples.resize(data.size());
        auto in=data.begin();
        for(unsigned k=0;k<=full;++k){
            auto width=k==full?tail:span;
            for(unsigned y=0;y<s.height;++y){
                std::copy_n(in,width,s.samples.begin()+std::size_t(y)*s.width+k*span);
                in+=width;
            }
        }
        // EOS-1D Mark III starts with two dummy samples before column zero.
        if(s.width==3984&&s.height==2622){
            std::move(s.samples.begin()+2,s.samples.end(),s.samples.begin());
            std::fill(s.samples.end()-2,s.samples.end(),0);
        }
        return std::move(s);
    }
};
}
bool has_cr2_signature(Bytes b)noexcept{
    return b.size()>=16&&std::equal(signature.begin(),signature.end(),b.begin());
}
std::uint64_t cr2_preview_end(Bytes header){
    check(has_cr2_signature(header));
    unsigned entries=0;
    Directory main(header,16,entries);
    main.text(271,"Canon");
    check(main.number(259,3)==6);
    const auto offset=main.number(273),size=main.number(279);
    check(offset>=22+12*entries&&size>=4);
    return std::uint64_t(offset)+size;
}
RawInfo cr2_info(Bytes b){return Layout(b).info;}
raw::Sensor raw::unpack_cr2(Bytes b){return Layout(b).decode();}
Image decode_cr2(Bytes b){return raw::render(raw::unpack_cr2(b));}
}
