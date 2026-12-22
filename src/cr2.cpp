#include "cr2.hpp"
#include "raw_jpeg.hpp"
#include "raw_parallel.hpp"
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
    Directory(Bytes b,unsigned offset,unsigned& count,Bytes maker={},bool allowOdd=false):file(b){
        begin=maker.empty()?16:std::size_t(maker.data()-b.data());
        end=maker.empty()?b.size():begin+maker.size();
        check(offset>=begin&&offset<end&&(allowOdd||!(offset&1)));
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
    bool paired{},oldColor{};
    int bias=2;
    unsigned mcuRows{};
    std::array<int,3> multipliers{};
    Bytes stream;
    explicit Layout(Bytes b){
        check(has_cr2_signature(b)&&b.size()<=256u*1024*1024);
        Directory main(b,16,info.entries);
        main.text(271,"Canon");
        Directory exif(b,main.number(34665),info.entries);
        auto note=exif.field(37500,7,0);
        Directory maker(b,static_cast<unsigned>(note.data()-b.data()),info.entries,note);
        auto id=maker.number(16);
        // Some EOS 350D / Rebel XT bodies put the raw IFD at an odd offset.
        Directory rawDir(b,le(b,12,4),info.entries,{},id==0x80000189);
        auto name=main.field(272,2,0);
        check(name.back()==0);
        std::string_view text(reinterpret_cast<const char*>(name.data()),name.size()-1);
        if(id==0x80000189&&text=="Canon EOS DIGITAL REBEL XT")text="Canon EOS 350D DIGITAL";
        // The G9 stores a GRBG white-balance table in ColorData1.
        const bool g9=id==0x2230000;
        auto color=g9?maker.field(0x29,1,2048):maker.field(0x4001,id<0x80000000?7:3,0);
        const auto layout=le(color,0);
        auto model=std::find_if(std::begin(profiles),std::end(profiles),[&](auto& p){
            return p.id==id&&text==p.model&&layout==p.layout&&color.size()==2*p.words;
        });
        check(model!=std::end(profiles));
        auto dim=maker.field(224,3,17);
        auto& s=sensor;
        s.width=le(dim,2);s.height=le(dim,4);
        check(le(dim,0)==34);
        auto kind=rawDir.field(50885,4,1,true);
        const auto mode=kind.empty()?1:le(kind,0,4);
        if(mode==4){
            // Only admit calibrated reduced RAW layouts. These are the
            // recorded pixel dimensions, independent of the display JPEG.
            if(id==0x80000261)bias=8;
            oldColor=id==0x80000287||id==0x80000218||id==0x80000261||id==0x80000281;
            if((id==0x80000349&&s.width==3360&&s.height==2240)||
               (id==0x80000287&&s.width==2592&&s.height==1728)||
               (id==0x80000218&&s.width==2808&&s.height==1872)||
               (id==0x80000261&&s.width==2376&&s.height==1584)||
               (id==0x80000281&&s.width==2448&&s.height==1632)||
               (id==0x80000328&&s.width==2736&&s.height==1824)||
               ((id==0x80000382||id==0x80000401)&&s.width==4320&&s.height==2880))mcuRows=1;
            else if((id==0x80000349&&s.width==5040&&s.height==3360)||
                    (id==0x80000289&&s.width==4104&&s.height==2736)||
                    (id==0x80000406&&s.width==4680&&s.height==3132))mcuRows=2;
            else check(false);
            unsigned pos=oldColor?78:layout==11?123:128;
            int peak=0;
            for(unsigned i=0;i<4;++i){
                int v=int(le(color,2*(pos+i)));
                check(v>=64&&v<=4096);
                peak=std::max(peak,v);
                if(i!=2)multipliers[i==3?2:i]=v;
            }
            for(auto& m:multipliers)m=m*peak/1024;
        }else check(mode==1&&s.width==model->width&&s.height==model->height);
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
            auto v=le(color,2*(model->wb+(g9?2*(i^1):i)));check(v>=64&&v<=16384);return double(v);
        };
        double green=(gain(1)+gain(2))*.5;
        s.camera.neutral={green/gain(0),1.,green/gain(3)};
        s.camera.matrix=true;s.camera.color[0]=model->matrix;
        check(rawDir.number(259,3)==6);
        if(mcuRows){
            s.channels=4;s.bayer=false;s.black.assign(4,0.);s.white.fill(16383);
            components=2+2*mcuRows;
        }
        auto slices=rawDir.field(50752,3,3,id==0x80000174||id==0x80000175); // EOS-1D Mark II and EOS 20D can omit slices.
        if(slices.empty())tail=s.width;
        else {full=le(slices,0);span=le(slices,2);tail=le(slices,4);}
        check(full<=32&&(!full||span)&&tail&&span%components==0&&tail%components==0);
        // G16/S120 advertise the unpadded single strip. SOF3 still
        // contains the full sensor width, checked by lossless_jpeg.
        if((id==0x3540000||id==0x3550000)&&!full&&!span&&tail==4176)tail=s.width;
        check(full*span+tail==s.width*(mcuRows?components/2:1));
        paired=components==4&&(!full||model->pairedSlices);
        stream=part(b,rawDir.number(273),rawDir.number(279));
        check(stream.size()>=4&&stream[0]==255&&stream[1]==216&&stream[stream.size()-2]==255&&stream.back()==217);
        info.width=s.width;info.height=s.height;info.depth=s.depth;info.channels=s.channels;info.bayer=s.bayer;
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
    void reduced(){
        auto& s=sensor;
        // Some bodies transpose the SOF frame but write the strips in
        // sensor order. SOF dimensions define only prediction restarts.
        auto data=raw::lossless_jpeg(stream,s.width*(1+mcuRows),s.height,15,false,3,false,mcuRows);
        auto words=data.data();
        s.samples.resize(std::size_t(s.width)*s.height*4);
        unsigned start=0;
        for(unsigned strip=0;strip<=full;++strip){
            unsigned stop=start+2*(strip==full?tail:span)/components;
            for(unsigned y=0;y<s.height;y+=mcuRows)for(unsigned x=start;x<stop;x+=2){
                auto dst=s.samples.data()+4*(y*s.width+x);
                for(unsigned j=0;j<mcuRows;++j){
                    dst[4*j*s.width]=words[2*j];dst[4*j*s.width+4]=words[2*j+1];
                }
                dst[1]=words[components-2];dst[2]=words[components-1];
                words+=components;
            }
            start=stop;
        }
        // Interpolate vertically before horizontally, repeating the last
        // sample at an odd boundary. All channels are still in camera space.
        if(mcuRows==2)for(unsigned y=1;y<s.height;y+=2){
            auto dst=s.samples.data()+4*y*s.width;
            auto above=dst-4*s.width,below=y+1<s.height?dst+4*s.width:above;
            for(unsigned x=0;x<s.width;x+=2)for(unsigned c:{1u,2u}){
                unsigned k=4*x+c;
                dst[k]=std::uint16_t((above[k]+below[k]+1)/2);
            }
        }
        raw::rows(s.height,s.width,[&](unsigned begin,unsigned end){
            for(unsigned y=begin;y<end;++y){
                auto row=s.samples.data()+4*y*s.width;
                for(unsigned x=1;x<s.width;x+=2)for(unsigned c:{1u,2u}){
                    unsigned k=4*x+c;
                    row[k]=std::uint16_t((row[k-4]+row[x+1<s.width?k+4:k-4]+1)/2);
                }
                for(unsigned x=0;x<s.width;++x){
                    auto dst=row+4*x;
                    int l=dst[0],u=dst[1]-16384,v=dst[2]-16384;
                    int rgb[]{l+v,l+((-778*u-2048*v)>>12),l+u};
                    if(oldColor){
                        u=4*u+bias;v=4*v+bias;
                        rgb[0]=l+((50*u+22929*v)>>14);
                        rgb[1]=l-((5640*u+11751*v+16383)>>14);
                        rgb[2]=l+((29040*u-101*v)>>14);
                    }
                    for(unsigned c=0;c<3;++c)
                        dst[c]=std::uint16_t(std::clamp((std::int64_t(rgb[c])*multipliers[c])>>10,
                                                      std::int64_t(0),std::int64_t(32767)));
                }
            }
        });
    }
    raw::Sensor decode(){
        if(mcuRows){reduced();return std::move(sensor);}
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
