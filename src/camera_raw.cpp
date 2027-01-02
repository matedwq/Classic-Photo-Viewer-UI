#include "camera_tone.hpp"
#include "jpeg.hpp"
#include "tiff.hpp"
#include "camera_codec.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "raw_jpeg.hpp"
#include "raw_parallel.hpp"
#include <bit>
#include <cmath>
#include <utility>

namespace cpv::raw::camera {
namespace {
using Text=std::string_view;
Text text(Bytes b){return {reinterpret_cast<const char*>(b.data()),b.size()};}
Text trimmed(Bytes b){
    Text s=text(b);
    s=s.substr(0,s.find('\0'));
    while(!s.empty()&&s.back()==' ')s.remove_suffix(1);
    return s;
}
struct Field:Data{
    unsigned step=0,type=0;
    explicit operator bool()const{return !b.empty();}
    unsigned count()const{return step?unsigned(b.size()/step):0;}
    unsigned at(unsigned index=0)const{
        require(index<count()&&step<=4);
        return get(std::size_t(index)*step,step);
    }
};
Data tiff(Bytes b){
    auto mark=text(part(b,0,2));
    require(mark=="II"||mark=="MM");
    return {b,mark=="II"};
}
struct Ifd{
    Data file{},items{};
    unsigned next{},base{};
    Ifd()=default;
    Ifd(Data f,std::size_t pos,unsigned& budget,unsigned origin=0):file(f),base(origin){
        auto n=f.word(pos);
        require(n<=4096-budget);
        budget+=n;
        items={part(f.b,pos+2,12*n),f.le};
        next=f.get(pos+2+12*n);
    }
    Field field(unsigned tag,bool prefix=false)const{
        Field found;
        for(std::size_t p=0;p<items.b.size();p+=12){
            if(items.word(p)!=tag)continue;
            auto type=items.word(p+2),n=items.get(p+4);
            require(!found&&type&&type<=13);
            constexpr unsigned sizes[]{0,1,1,2,4,8,1,1,2,4,8,4,8,4};
            auto step=sizes[type];
            auto len=std::size_t(n)*step;
            if(prefix&&len>4&&items.get(p+8)<file.b.size()){
                len=std::min(len,file.b.size()-items.get(p+8));
                require(len>4);
            }
            require(len<=4||items.get(p+8)>=base);
            Bytes b=len<=4?items.b.subspan(p+8,len):part(file.b,items.get(p+8)-base,len);
            found={{b,file.le},step,type};
        }
        return found;
    }
    unsigned num(unsigned tag,unsigned fallback=0)const{
        auto a=field(tag);
        if(!a)return fallback;
        require(a.count()==1&&a.step<=4);
        return a.at();
    }
    Text str(unsigned tag)const{
        auto data=field(tag).b;
        require(data.size()<=256);
        return trimmed(data);
    }
};
#include "kodak_dc25.inc"
// The camera JPEG may include an intermediate preview in its Sigma
// MakerNote. Both offsets are TIFF-relative, bounded to this APP1 segment.
Bytes sigma_preview(Bytes jpeg){
    if(jpeg.size()<20||Data{jpeg}.get(0)!=0xffd8ffe1u||
       text(jpeg.subspan(6,6))!=Text("Exif\0\0",6))return {};
    try{
        unsigned size=Data{jpeg}.word(4);
        require(size>=16);
        auto file=tiff(part(jpeg,12,size-8));
        require(file.word(2)==42);
        unsigned budget=0;
        Ifd root(file,file.get(4),budget);
        auto exif=root.num(0x8769);
        if(!exif)return {};
        auto note=Ifd(file,exif,budget).field(0x927c).b;
        if(note.size()<16||text(note.first(8))!=Text("SIGMA\0\0\0",8))return {};
        auto version=note[9];
        if(version!=2&&version!=3)return {};
        Ifd maker({note,file.le},10,budget);
        auto tag=version==2?0x1au:0x1cu;
        auto pos=maker.num(tag),length=maker.num(tag+1);
        if(!pos||length<4)return {};
        auto image=part(file.b,pos,length);
        require(Data{image}.word(0)==0xffd8&&Data{image}.word(length-2)==0xffd9);
        return image;
    }catch(const std::runtime_error&){return {};}
}
// DiMAGE Z2 has no TIFF or MRM header. Each of its two fields ends
// on a 512-byte sector boundary with the same 106-word fill pattern.
constexpr unsigned z2_field=2288*855*3/2;
constexpr unsigned z2_stride=(z2_field+511)&~511u;
bool z2(Bytes b){
    if(b.size()!=2*z2_stride)return false;
    const auto word=b.subspan(z2_field,4);
    if(std::all_of(word.begin(),word.end(),[&](auto v){return v==word[0];}))return false;
    for(unsigned i=z2_field;i<z2_stride;++i)
        if(b[i]!=word[i%4]||b[z2_stride+i]!=word[i%4])return false;
    return true;
}
// The RD 175 has no TIFF directory. Check the three CCD fields, row
// flags and alternating blank records at the end before claiming a dump.
bool minolta_rd175(Bytes b){
    if(b.size()!=512+1482*768||b[0]||b[1]||b[2]!=0x21||b[3]!=4)return false;
    auto rows=b.subspan(512);
    for(unsigned i=0;i<1482;++i)if(rows[i*768]>2)return false;
    for(unsigned i=1476;i<1482;++i){
        auto record=rows.subspan(i*768,768);
        bool zero=std::all_of(record.begin(),record.end(),[](auto x){return x==0;});
        if(zero!=bool(i&1))return false;
    }
    return true;
}
#include "camera_flat.inc"
// The legacy Raspberry Pi still camera writes a complete JPEG, then a
// fixed-size BRCM block. The JPEG dimensions can be a resized crop.
struct Module {
    Text name;
    unsigned w,h,bits,pitch,rows,black;
    std::array<unsigned,4> phase;
    std::array<int,9> matrix;
    unsigned size()const{return 32768+pitch*rows;}
};
constexpr Module modules[]{
    {"RP_imx477",4056,3040,12,6112,3056,256,{2,1,1,0},{5603,-1351,-600,-2872,11180,2132,600,453,5821}},
    {"RP_imx219",3280,2464,10,4128,2480,66,{2,1,1,0},{5302,1083,-728,-5320,14112,1699,-863,2371,5136}},
    {"RP_ov5647",2592,1944,10,3264,1952,16,{1,2,0,1},{12782,-4059,-379,-478,9066,1413,1340,1513,5176}}
};
const Module* module(Bytes b,std::uint64_t length){
    if(length<=6404096||length>256ull*1024*1024||b.size()<16||
       text(b.first(4))!="\xff\xd8\xff\xe1"||text(b.subspan(6,6))!=Text("Exif\0\0",6))return nullptr;
    const auto end=4+Data{b}.word(4);
    if(end<26||end>=length)return nullptr;
    auto d=tiff(b.first(std::min<std::size_t>(end,b.size())).subspan(12));
    if(d.word(2)!=42)return nullptr;
    unsigned entries=0;
    Ifd root(d,d.get(4),entries);
    if(root.str(271)!="RaspberryPi")return nullptr;
    auto model=root.str(272);
    for(auto& m:modules)if(model==m.name&&length>m.size()+end)return &m;
    return nullptr;
}
bool module_header(const Module& m,Bytes b){
    if(b.size()<274||text(b.first(4))!="BRCM")return false;
    Data d{b,true};
    return d.word(208)==m.w&&d.word(210)==m.h&&d.word(246)==m.bits&&
           d.word(270)==m.w&&d.word(272)==m.h;
}
CameraInfo broadcom(const Module& m,Bytes b,Sensor* sensor){
    require(b.size()>m.size());
    auto block=b.last(m.size());
    require(module_header(m,block));
    CameraInfo info;
    info.format="RAW";info.model=m.name;
    info.width=info.crop_width=m.w;info.height=info.crop_height=m.h;
    info.depth=m.bits;info.bayer=true;info.channels=1;info.work_pixels=m.w*m.h;
    info.orientation=info.preview_orientation=1;
    info.preview=b.first(b.size()-block.size());
    auto tags=tiff(part(b,12,Data{b}.word(4)-8));
    Ifd root(tags,tags.get(4),info.entries);
    info.preview_width=root.num(256);info.preview_height=root.num(257);
    const auto o=root.num(274,1);
    if(o>=1&&o<=8)info.orientation=info.preview_orientation=o;
    if(!sensor)return info;
    auto& s=*sensor;
    s.width=s.w=s.right=m.w;s.height=s.h=s.bottom=m.h;
    s.orientation=info.orientation;s.depth=m.bits;s.channels=1;s.bayer=true;s.directional=true;
    s.black={double(m.black)};s.white.fill((1u<<m.bits)-1);
    s.pattern=m.phase;s.camera.matrix=true;
    for(unsigned i=0;i<9;++i)s.camera.color[0][i]=m.matrix[i]/10000.;
    // The ASCII capture record lives inside APP1. A missing record
    // leaves the calibrated daylight default in effect.
    auto gain=[&](Text name){
        auto t=text(tags.b);
        auto at=t.find(name);
        if(at==Text::npos)return 0.;
        t.remove_prefix(at+name.size());
        auto digit=[](char c){return c>='0'&&c<='9';};
        if(t.size()<5||!digit(t[0])||t[1]!='.'||!digit(t[2])||!digit(t[3])||!digit(t[4]))return 0.;
        return (1000*(t[0]-'0')+100*(t[2]-'0')+10*(t[3]-'0')+t[4]-'0')/1000.;
    };
    const double red=gain(" gain_r="),blue=gain(" gain_b=");
    if(red>=.125&&blue>=.125)s.camera.neutral={1/red,1.,1/blue};
    s.samples.resize(std::size_t(m.w)*m.h);
    // MIPI RAW10/12 put the high bytes first, then the low bits of
    // the group in increasing pixel order. Ignore line and frame padding.
    rows(m.h,m.w,[&](unsigned first,unsigned last){
        for(unsigned y=first;y<last;++y){
            auto p=block.data()+32768+y*m.pitch;
            auto out=s.samples.data()+y*m.w;
            if(m.bits==12){
                for(unsigned x=0;x<m.w;x+=2,p+=3){
                    out[x]=std::uint16_t((p[0]<<4)|(p[2]&15));
                    out[x+1]=std::uint16_t((p[1]<<4)|(p[2]>>4));
                }
            }else{
                for(unsigned x=0;x<m.w;x+=4,p+=5)
                    for(unsigned k=0;k<4;++k)out[x+k]=std::uint16_t((p[k]<<2)|((p[4]>>(2*k))&3));
            }
        }
    });
    return info;
}

// ARRI image frames and Sinar capture files have no JPEG dependency.
// Only admit the packed sensor representation described by the header.
CameraInfo capture(Bytes b,Text format,Sensor* sensor,TiffInput* source=nullptr,
                   unsigned origin=0,unsigned rootOffset=0,unsigned edge=0,Image* thumb=nullptr){
    CameraInfo info;
    info.format=format;info.bayer=true;info.channels=1;info.compression=1;
    unsigned w,h;
    const bool arri=format=="ARI";
    Bytes data;
    auto geometry=[&]{
        require(w>=4&&h>=4&&!(w&1)&&!(h&1)&&w<=16384&&h<=16384&&
                std::uint64_t(w)*h<=40u*1024*1024);
        info.width=info.crop_width=w;info.height=info.crop_height=h;
        info.work_pixels=w*h;
        info.reduced_width=w/2;info.reduced_height=h/2;
    };
    if(arri){
        Data file{b,true};
        w=file.get(20);h=file.get(24);
        geometry();
        require(file.get(12)==3&&file.get(28)==66&&file.get(32)==1&&
                file.get(8)>=4096&&file.get(68)==file.get(8)&&file.get(72)==w*h/2*3);
        data=part(b,file.get(68),file.get(72));
        info.orientation=1;info.depth=12;
        if(!sensor)return info;
        auto& s=*sensor;
        s.pattern={2,1,1,0};
        const unsigned black=file.get(120);
        require(black<4095);
        s.black={double(black)};s.white.fill(4095);
        for(unsigned i=0;i<3;++i){
            float gain=std::bit_cast<float>(file.get(100+i*4));
            require(gain>=.125f&&gain<=8);
            s.camera.neutral[i]=1./gain;
        }
    }else{
        Data file{b,false};
        Ifd root(file,source?rootOffset-origin:file.get(4),info.entries,origin);
        info.model=root.str(272);
        require(root.str(271)=="Sinar AG"&&info.model.starts_with("Sinarback")&&root.next>origin&&root.field(50453));
        Ifd frame(file,root.next-origin,info.entries,origin);
        w=frame.num(256);h=frame.num(257);
        geometry();
        require(!file.le&&frame.num(258)==16&&frame.num(259)==1&&frame.num(277)==1&&
                frame.num(262)==32803&&frame.num(322)==w&&frame.num(323)==h&&
                frame.num(325)==2*w*h);
        const auto offset=frame.num(324);
        if(source)require(std::uint64_t(offset)+2*w*h<=source->length);
        else data=part(b,offset,2*w*h);
        auto phase=frame.field(33422);
        require(phase.count()==4&&phase.at(0)==1&&phase.at(1)==0&&phase.at(2)==2&&phase.at(3)==1);
        info.depth=16;info.orientation=frame.num(274,1);
        require(info.orientation>=1&&info.orientation<=8);
        if(!sensor||source){
            unsigned pw=root.num(256),ph=root.num(257),po=root.num(274,1);
            auto bits=root.field(258);
            // eVolution writes the three external SHORTs little-endian
            // even in an MM directory. Require three equal widths and
            // verify the uncompressed strip length independently.
            bool rgb8=bits.step==2&&bits.count()==3&&(bits.at()==8||bits.at()==0x800)&&
                      bits.at(1)==bits.at()&&bits.at(2)==bits.at();
            if(pw&&ph&&pw<=4096&&ph<=4096&&po>=1&&po<=8&&root.num(259)==1&&
               root.num(262)==2&&root.num(277)==3&&root.num(284,1)==1&&rgb8&&
               root.num(279)==pw*ph*3){
                const unsigned rgb=root.num(273);
                info.rgb_width=pw;info.rgb_height=ph;info.rgb_orientation=po;
                if(!source)info.rgb_preview=part(b,rgb,pw*ph*3);
                else if(std::max(pw,ph)>=edge && po<=4 && info.orientation<=4 &&
                        std::min(pw*h,ph*w)*100ull>=std::max(pw*h,ph*w)*98ull &&
                        std::uint64_t(rgb)+3*pw*ph<=source->length){
                    std::vector<std::uint8_t> pixels(3*pw*ph);
                    source->read(source->context,rgb,pixels);
                    *thumb={pw,ph,std::vector<std::uint8_t>(4*pw*ph,255)};
                    for(unsigned i=0;i<pw*ph;++i)
                        for(unsigned c=0;c<3;++c)thumb->pixels[4*i+c]=pixels[3*i+2-c];
                    info.work_pixels=pw*ph;
                    return info;
                }
            }
            if(!sensor)return info;
        }
        if(source){
            // A large shell request may need the sensor itself. Read into
            // the final sample array. The stream enforces the total byte cap.
            require(2*w*h<=64u*1024*1024);
            sensor->samples.resize(w*h);
            std::span bytes(reinterpret_cast<std::uint8_t*>(sensor->samples.data()),2*w*h);
            source->read(source->context,offset,bytes);
            data=bytes;
        }
        sensor->pattern={1,0,2,1};
        sensor->black={50};sensor->white.fill(65535);
    }
    auto& s=*sensor;
    s.width=s.right=s.w=w;s.height=s.bottom=s.h=h;
    s.orientation=info.orientation;s.depth=info.depth;s.channels=1;s.bayer=s.directional=true;
    s.samples.resize(w*h);
    rows(h,w,[&](unsigned first,unsigned last){
        for(unsigned y=first;y<last;++y){
            auto dst=s.samples.data()+y*w;
            if(arri){
                auto p=data.data()+y*w/2*3;
                for(unsigned x=0;x<w;x+=2,p+=3){
                    dst[x]=std::uint16_t(p[0]|((p[1]&15)<<8));
                    dst[x+1]=std::uint16_t((p[1]>>4)|(p[2]<<4));
                }
            }else{
                auto p=data.data()+y*w*2;
                for(unsigned x=0;x<w;++x,p+=2)dst[x]=std::uint16_t(p[0]*256+p[1]);
            }
        }
    });
    // Unknown exposure, and a 16-bit storage range on the Sinar that
    // substantially exceeds the useful signal. Use a robust highlight
    // level without modifying any sensor code. Same mapping for thumbnails.
    std::array<unsigned,4096> histogram{};
    const unsigned shift=s.depth-12;
    for(auto v:s.samples)++histogram[v>>shift];
    unsigned tail=0,bin=4095;
    while(bin>0&&(tail+=histogram[bin])<=w*h/1000)--bin;
    double level=double(((bin+1)<<shift)-1)-s.black[0];
    if(level>0)s.camera.exposure=std::min(6.,std::log2((s.white[0]-s.black[0])/level));
    return info;
}

constexpr bool pixel_shift_body(Text model){
    return model=="ILCE-7RM3"||model=="ILCE-7RM3A"||model=="ILCE-7RM4"||
           model=="ILCE-7RM4A"||model=="ILCE-7RM5"||model=="ILCE-1"||model=="ILCE-1M2";
}
Text identify(Bytes b){
    if(b.size()<16)return {};
    auto header=text(b.first(16));
    if(header.substr(0,2)=="II"&&header.substr(6,8)=="HEAPCCDR")return "CRW";
    if(b[0]==255&&b[1]==216){
        if(auto m=module(b,b.size());m&&module_header(*m,b.last(m->size())))return "RAW";
        return {};
    }
    if(header.starts_with("ARRI\x12\x34\x56\x78"))return "ARI";
    if(header.starts_with("FOVb"))return "X3F";
    if(z2(b))return "MRW";
    if(minolta_rd175(b))return "MDC";
    // Prefer the explicit sensor identifier, CFA and transfer table.
    if(header=="KodakCommonInfo "&&b.size()==3160+2864*2152){
        Data h{b,true};
        if(text(b.subspan(16,4))=="Hebe"&&h.get(84)==3160&&h.word(88)==2864&&h.word(90)==2152&&
           text(b.subspan(92,4))=="RGGB"&&h.word(680)==2864&&h.word(682)==2152&&
           text(b.subspan(728,4))=="C603")return "RAW";
    }
    if(header.substr(0,4)==Text("\0MRM",4))return "MRW";
    if(header=="FUJIFILMCCD-RAW ")return "RAF";
    if(header.substr(4,8)=="ftypcrx ")return "CR3";
    if(!header.starts_with("II")&&!header.starts_with("MM")){
        if(header.starts_with("BM")||header.starts_with("GIF8")||header.starts_with("RIFF")||
           header.starts_with("%PDF")||header.substr(4,4)=="ftyp"||(b[0]==255&&b[1]==216)||
           (b[0]==137&&header.substr(1,3)=="PNG"))return {};
        if(const auto* f=flat_sensor(b))return f->format;
        return {};
    }
    Data f=tiff(b);
    auto type=f.word(2);
    if(type==0x4f52||type==0x5352)return "ORF";
    if(type==85){
        unsigned n=0;
        Ifd root(f,f.get(4),n);
        // Older unversioned RAW and version 3 predate the RW2 layout.
        // A standard strip is also valid with later packed modes.
        if(!root.field(280)&&root.field(273)&&root.field(279)&&root.num(45)<4&&
           (root.str(271)=="LEICA"||root.str(271)=="Panasonic"))return "RAW";
        return root.str(271)=="LEICA"||root.str(271)=="LEICA CAMERA AG"?"RWL":"RW2";
    }
    if(type!=42||header.substr(8,3)=="CR\x02")return {};
    unsigned count=0;
    Ifd root(f,f.get(4),count);
    if(root.field(50706))return {};
    auto make=root.str(271),model=root.str(272);
    if(make=="Sinar AG"&&model.starts_with("Sinarback")&&root.next&&root.field(50453))return "STI";
    if((root.num(262)==32803||root.num(262)==34892)&&(make.starts_with("PENTAX")||make.starts_with("RICOH")||
        model.starts_with("SAMSUNG GX")||model=="GX-1L"))return "PEF";
    if(make=="SONY"&&model=="DSC-F828"&&root.num(256)==3360&&root.num(257)==2460&&
       root.num(277)==3&&root.field(258).at()==14)return "SRF";
    if(header.substr(8,8)=="IIIICwaR"&&(make.starts_with("Phase One")||make=="Leaf"))return "IIQ";
    if(root.field(34310,true)&&root.field(324)&&text(root.field(34310,true).b).starts_with("PKTS"))return "MOS";
    if(!root.field(330))return {};
    if(make=="Eastman Kodak Company"&&model=="KODAK DC25 DIGITAL CAMERA")return "K25";
    if(make=="EASTMAN KODAK COMPANY"&&root.field(0xfe00)&&model.starts_with("KODAK "))return "KDC";
    if(make=="Kodak"&&model.starts_with("DCS"))return "DCR";
    if(make=="KODAK"&&f.le&&(model.starts_with("DCS460D ")||
       model.starts_with("EOSDCS1B ")||model.starts_with("EOSDCS3C ")))return "DCS";
    if(make=="Hasselblad"&&!f.le&&root.field(50708))return "FFF";
    if(make=="HASSELBLAD"&&model=="Lunar")return "ARW";
    if(make=="SONY"&&pixel_shift_body(model)){
        const auto subs=root.field(330);
        if(subs.count()==1&&subs.at()&&subs.at()+2ull<=b.size()){
            Ifd dir(f,subs.at(),count);
            if(dir.num(262)==32892&&dir.num(277)==4)return "ARQ";
        }
    }
    if(make=="SONY")return model=="DSC-R1"?"SR2":"ARW";
    if(make=="SEIKO EPSON CORP."&&model.starts_with("R-D1"))return "ERF";
    if(make=="Mamiya-OP Co.,Ltd."&&model=="MAMIYA ZD")return "MEF";
    if(make=="Hasselblad"&&root.str(50708).starts_with("Hasselblad"))return "3FR";
    if(make=="SAMSUNG")return "SRW";
    if(make=="Nikon"&&(model=="Nikon COOLSCAN IV ED"||model=="Nikon COOLSCAN V ED"))return "NEF";
    if(make.starts_with("NIKON"))
        return model.starts_with("COOLPIX ")&&model!="COOLPIX A"?"NRW":"NEF";
    return {};
}
struct Profile{
    Text format,model;
    unsigned width,height,x,y,w,h;
    Text phase;
    unsigned black,white;
    std::array<int,9> xyz;
};
// Physical dimensions and nominal color calibration, independently checked
// on the camera corpus. Per-shot gains are read from camera metadata.
constexpr Profile profiles[]{
#include "camera_profiles.inc"
};
// Lumix bodies can change both the packed line width and the unused
// columns when switching aspect ratio. Do not infer a sensor layout from
// the embedded JPEG. A cropped mode must also match its packing and depth.
struct CropMode {
    Text model;
    unsigned width,height,active,depth,version;
};
constexpr CropMode crops[]{
#include "camera_crops.inc"
};
// Shared Sony word mask, restarted for each independent section.
template<class Emit> void sony_words(Bytes bytes,unsigned key,Emit emit){
    std::array<unsigned,128> pad{};

    for(unsigned i=0;i<4;++i)pad[i]=key=key*48828125u+1;
    pad[3]=(pad[3]<<1)|((pad[0]^pad[2])>>31);
    for(unsigned i=4;i<127;++i)pad[i]=((pad[i-4]^pad[i-2])<<1)|((pad[i-3]^pad[i-1])>>31);
    for(unsigned i=0;i<bytes.size()/4;++i){
        auto mask=pad[(i+127)&127]=pad[i&127]^pad[(i+64)&127];
        unsigned word=0;
        for(unsigned j=0;j<4;++j)word=(word<<8)|bytes[i*4+j];
        emit(i,word^mask);
    }
}
void srf_samples(Sensor& s,Bytes b){
    const unsigned table=200896;
    auto seed=Data{b}.get(table+4*b[table]);
    std::array<std::uint8_t,28> header{};
    sony_words(part(b,164600,header.size()),seed,[&](unsigned i,unsigned word){
        for(unsigned j=0;j<4;++j)header[4*i+j]=std::uint8_t(word>>(24-8*j));
    });
    auto key=Data{header,true}.get(22);
    s.samples.resize(std::size_t(s.width)*s.height);
    sony_words(part(b,862144,2*s.samples.size()),key,[&](unsigned i,unsigned pair){
        require(!(pair&0xc000c000u));
        s.samples[2*i]=std::uint16_t(pair>>16);
        s.samples[2*i+1]=std::uint16_t(pair);
    });
}
// Legacy Sony ARW carries the white balance in a masked, file-relative
// private directory. Unmask only this bounded metadata, never the raster.
void sony_gains(const Ifd& root,Sensor& s,unsigned& count){
    auto offset=root.field(50740);
    if(offset.b.size()!=4)return;
    Ifd d(root.file,offset.get(0),count);
    auto start=d.num(0x7200),size=d.num(0x7201);
    auto seed=d.field(0x7221);
    if(!size||size>1024*1024||seed.b.size()!=4)return;
    auto bytes=part(root.file.b,start,size);
    std::vector<std::uint8_t> unmasked(size);
    sony_words(bytes,seed.get(0),[&](unsigned i,unsigned value){
        for(unsigned j=0;j<4;++j)unmasked[i*4+j]=std::uint8_t(value>>(24-8*j));
    });
    Data meta{unmasked,true};
    unsigned entries=meta.word(0);
    require(entries<=4096-count);
    count+=entries;
    for(unsigned i=0;i<entries;++i){
        unsigned at=2+12*i;
        if(meta.word(at)!=0x7313)continue;
        auto loc=meta.get(at+8);
        require(loc>=start);
        Data wb{part(unmasked,loc-start,8),true};
        double red=wb.word(0),green=wb.word(2),blue=wb.word(6);
        if(red>0&&green>0&&blue>0)s.camera.neutral={green/red,1.,green/blue};
        break;
    }
}
struct Layout{
    CameraInfo info;
    Sensor s;
    Payload p,reduced;
    Field tile_offsets,tile_sizes;
    // Physical order need not match logical row order. Retain checked
    // spans only, never a second packed copy of the entire sensor.
    std::vector<Bytes> strips;
    void sensor_strips(const Ifd& raw,unsigned stride){
        auto offsets=raw.field(273),sizes=raw.field(279);
        const auto rows=raw.num(278,s.height);
        require(rows && stride && s.height && s.height<=65536 && offsets &&
                offsets.count()==sizes.count() && offsets.count()<=32768 &&
                offsets.count()==1+(s.height-1)/rows);
        std::vector<std::pair<size_t,size_t>> ranges;
        for(unsigned i=0;i<offsets.count();++i){
            auto offset=offsets.at(i),len=sizes.at(i);
            require(offset && len==std::uint64_t(stride)*std::min(rows,s.height-i*rows));
            strips.push_back(part(raw.file.b,offset,len));
            ranges.emplace_back(offset,size_t(offset)+len);
        }
        std::sort(ranges.begin(),ranges.end());
        for(size_t j=1;j<ranges.size();++j)require(ranges[j-1].second<=ranges[j].first);
        p.stream=strips.front();
    }
    Data row_black{},column_black{};
    unsigned split_x{},split_y{};
    unsigned sony_origin{},tile_base{};
    void preview(Bytes b){
        const auto [w,h]=preview_dimensions(b);
        if(std::uint64_t(w)*h>std::uint64_t(info.preview_width)*info.preview_height){
            info.preview_width=w;info.preview_height=h;info.preview=b;
        }
    }
    // Optional single-strip camera RGB for Explorer. Invalid optional
    // metadata must not prevent development of the main sensor.
    void rgb_preview(const Ifd& d){
        if(info.format!="3FR"&&info.format!="MEF"&&info.format!="FFF"&&info.format!="IIQ"&&
           info.format!="ERF"&&info.format!="SR2"&&info.format!="DCR"&&info.format!="KDC")return;
        try{
            if(d.num(259)!=1||d.num(262)!=2||d.num(277)!=3||d.num(284,1)!=1)return;
            auto depth=d.field(258);
            if(depth.count()!=3||depth.at()!=8||depth.at(1)!=8||depth.at(2)!=8)return;
            unsigned w=d.num(256),h=d.num(257),o=d.num(274,s.orientation);
            auto n=std::uint64_t(w)*h;
            if(!w||!h||o<1||o>8||n>2*1024*1024||n*3<=info.rgb_preview.size()||
               d.num(278,h)<h||d.num(279)!=3*n||!d.num(273))return;
            info.rgb_preview=part(d.file.b,d.num(273),3*n);
            info.rgb_width=w;info.rgb_height=h;info.rgb_orientation=o;
        }catch(const std::runtime_error&){}
    }
    void preview(const Ifd& d,unsigned off=513,unsigned len=514){
        rgb_preview(d);
        try{
            auto size=d.num(len);
            if(size)preview(part(d.file.b,d.num(off),size));
        }catch(const std::runtime_error&){}
    }
    // Pentax and Olympus store R, G1, G2, B, even on BGGR sensors.
    // Retain the common pedestal for the four-exposure Pentax merger.
    void site_levels(Field field,bool merged=false){
        if(field.count()!=4)return;
        s.black={double(field.at())};
        if(!merged&&field.step==2&&(field.at(1)!=field.at()||field.at(2)!=field.at()||field.at(3)!=field.at()))
            s.black={double(field.at()),double(field.at(1)),double(field.at(2)),double(field.at(3))};
    }
    void gains(double red,double green,double blue){
        if(red>0&&green>0&&blue>0&&green/red>.05&&green/red<8&&green/blue>.05&&green/blue<8)
            s.camera.neutral={green/red,1.,green/blue};
    }
    void maker_note(const Ifd& root,const Ifd& raw){
        auto format=info.format;
        if(format=="ARW"){
            // Preproduction bodies can use a placeholder in the public IFD.
            // Resolve only a matching MakerNote ID, mosaic and storage mode.
            if(info.model=="MODEL-NAME"&&root.str(271)=="SONY"&&s.depth==14&&
               raw.num(262)==32803&&raw.num(277)==1&&root.num(34665)){
                auto cfa=raw.field(33422);
                Ifd exif(root.file,root.num(34665),info.entries);
                auto note=exif.field(37500).b;
                if(cfa.type==1&&cfa.count()==4&&cfa.at()==0&&cfa.at(1)==1&&cfa.at(2)==1&&cfa.at(3)==2&&
                   note.size()>=18){
                    Ifd maker({note,root.file.le},0,info.entries);
                    auto id=maker.field(0xb001);
                    if(id.type==3&&id.count()==1){
                        if(id.at()==388&&s.width==7040&&s.height==4688&&p.packing==1)info.model="ILCE-7M4";
                        if(id.at()==383&&s.width==4288&&s.height==2848&&p.packing==32767)info.model="ILCE-7SM3";
                    }
                }
            }
            auto curve=raw.field(0x7010);
            if(curve)for(unsigned i=0;i<4;++i)p.curve[i]=curve.at(i);
            auto wb=raw.field(0x7313);
            if(wb.b.size()==8)gains(wb.word(0),wb.word(2),wb.word(6));
            else{
                // Private white balance is optional. A stripped or stale
                // directory must not invalidate the separate sensor strips.
                try{sony_gains(root,s,info.entries);}catch(const std::runtime_error&){}
            }
            return;
        }
        auto& n=info.entries;
        if(!root.num(34665))return;
        Ifd exif(root.file,root.num(34665),n);
        auto note=exif.field(37500).b;
        if(note.size()<18)return;
        Text head=text(note.first(16));
        if((format=="NEF"||format=="NRW")&&head.starts_with("Nikon")){
            Data nik=tiff(note.subspan(10));
            Ifd m(nik,nik.get(4),n);
            auto wb=m.field(12);
            if(wb.b.size()>=16&&wb.get(4)&&wb.get(12))
                gains(double(wb.get(0))/wb.get(4),1.,double(wb.get(8))/wb.get(12));
            else if(format=="NRW"){
                // NRW stores the two green gains separately and halves red and blue.
                auto block=m.field(0x14).b;
                if(block.size()>=8){
                    auto version=text(block.first(8));
                    const unsigned pos=version=="NRW 0100"?1556:
                        (version=="NRW 0101"||version=="NRW 0102")?56:0;
                    if(pos&&block.size()>=pos+16){
                        Data v{block.subspan(pos,16),true};
                        gains(2.*v.get(0),v.get(4),2.*v.get(12));
                    }
                }
            }
            p.meta=m.field(0x96);
            // Nikon PreviewIFD offsets are relative to its private TIFF,
            // not the outer file. A broken optional JPEG must not prevent RAW development.
            try{
                if(auto pos=m.num(17)){
                    auto entries=n;
                    Ifd small(nik,pos,entries);
                    if(small.num(259)==6){
                        info.small_preview=part(nik.b,small.num(513),small.num(514));
                        n=entries;
                    }
                }
            }catch(const std::runtime_error&){}
        }else if(format=="NEF"&&info.model=="NIKON D1X"&&!head.starts_with("Nikon")){
            // Early D1X bodies use the outer TIFF byte order and absolute
            // offsets. The DX predictor block is stored in tag 0x8c.
            Ifd m(root.file,std::size_t(note.data()-root.file.b.data()),n);
            auto curve=m.field(0x8c);
            if(text(curve.b).starts_with("DX"))p.meta=curve;
            auto wb=m.field(12);
            if(wb.b.size()>=16&&wb.get(4)&&wb.get(12))
                gains(double(wb.get(0))/wb.get(4),1.,double(wb.get(8))/wb.get(12));
        }else if(format=="PEF"){
            bool modern=head.starts_with("PENTAX");
            if(!modern&&!head.starts_with("AOC"))unsupported();
            Ifd m(modern?Data{note,root.file.le}:root.file,modern?10:
                std::size_t(note.data()-root.file.b.data())+6,n);
            p.meta=m.field(0x220);
            auto wb=m.field(0x201),black=m.field(0x200);
            if(wb.count()==4)gains(wb.at(),wb.at(1),wb.at(3));
            site_levels(black,root.field(330).count()==3);
            for(unsigned pos=root.next,i=0;pos&&i<3;++i){
                Ifd other(root.file,pos,n);preview(other);pos=other.next;
            }
        }else if(format=="ORF"&&(head.starts_with("OM SYSTEM")||head.starts_with("OLYMPUS"))){
            Data oly{note,true};
            Ifd m(oly,head.starts_with("OM")?16:12,n);
            if(auto pos=m.num(0x2040)){
                Ifd processing(oly,pos,n);
                auto wb=processing.field(256);
                if(wb.count()>=2)gains(wb.at(),wb.count()>2?wb.at(2):256,wb.at(1));
                auto black=processing.field(0x600);
                site_levels(black);
            }
            if(auto pos=m.num(0x2020)){
                Ifd settings(oly,pos,n);
                auto start=settings.num(257),size=settings.num(258);
                auto off=std::size_t(note.data()-root.file.b.data())+start;
                if(off<=root.file.b.size()&&size<=root.file.b.size()-off)preview(root.file.b.subspan(off,size));
            }
        }else if(format=="SRW"){
            Ifd m({note,root.file.le},0,n);
            auto wb=m.field(0xa021),offset=m.field(0xa020);
            if(wb.count()>=4&&offset.count()>=4){
                auto gain=[&](unsigned i){return double(wb.at(i))-offset.at(i);};
                gains(gain(0),gain(1),gain(3));
            }
            if(auto pos=raw.num(0xa010))p.meta={part(root.file.b,pos,raw.num(0xa011)),root.file.le};
        }
    }
    void minolta(Bytes b){
        if(z2(b)){
            info.model="DiMAGE Z2";
            s.width=2288;s.height=1710;s.depth=12;
            p.stream=b;p.packing=1;
            return;
        }
        Data file{b};
        const auto chunks=part(b,8,file.get(4));
        p.stream=b.subspan(8+chunks.size());
        Data blocks{chunks},wb;
        for(std::size_t pos=0;pos<chunks.size();){
            require(++info.entries<=128);
            const auto kind=blocks.get(pos);
            Data fields{part(chunks,pos+8,blocks.get(pos+4))};
            pos+=8+fields.b.size();
            if(kind==0x505244){ // PRD
                require(info.model.empty()&&fields.b.size()>=24);
                info.model=text(fields.b.first(8));
                s.height=fields.word(8);s.width=fields.word(10);
                s.depth=fields.b[17];p.packing=1;
                require(s.depth==12&&(fields.b[16]==12||fields.b[16]==16));
                require(std::uint64_t(s.width)*s.height*fields.b[16]==8*p.stream.size());
            }else if(kind==0x574247)wb=fields; // WBG
            else if(kind==0x545457){ // TTW
                auto exif=tiff(fields.b);
                Ifd root(exif,exif.get(4),info.entries);
                s.orientation=root.num(274,1);
                if(root.next)preview(Ifd(exif,root.next,info.entries));
            }
        }
        if(wb.b.size()==12){
            double v[4];
            for(unsigned i=0;i<4;++i)v[i]=double(wb.word(4+i*2))/(1u<<(wb.b[i]&15));
            if(info.model=="27470002")gains(v[2],v[0],v[1]);
            else gains(v[0],v[1],v[3]);
        }
    }
    // A Phase One file has a TIFF preview and a separate, relative directory
    // for the sensor planes. The TIFF strip is never the sensor payload.
    void phase_one(Data file){
        Data back{file.b.subspan(8),true};
        auto pos=back.get(8);
        auto count=back.get(pos);
        require(count<=4096-info.entries);
        info.entries+=count;
        Data entries{part(back.b,std::size_t(pos)+8,count*16),true};
        unsigned split=0;
        for(unsigned i=0;i<count;++i){
            auto tag=entries.get(i*16),size=entries.get(i*16+8),v=entries.get(i*16+12);
            switch(tag){
            case 0x107:
                if(size==12){
                    Data wb{part(back.b,v,12),true};
                    gains(std::bit_cast<float>(wb.get(0)),std::bit_cast<float>(wb.get(4)),
                          std::bit_cast<float>(wb.get(8)));
                }
                break;
            case 0x108:s.width=v;break;
            case 0x109:s.height=v;break;
            case 0x10e:p.packing=v;break;
            case 0x10f:p.stream=part(back.b,v,size);break;
            case 0x21c:p.meta={part(back.b,v,size),true};break;
            case 0x21d:split=v;break;
            case 0x222:split_x=v;break;
            case 0x224:split_y=v;break;
            case 0x223:case 0x225:
                if(entries.get(i*16+4)==2&&size<=4*65536&&v<=back.b.size()&&size<=back.b.size()-v)
                    (tag==0x223?row_black:column_black)=Data{back.b.subspan(v,size),true};
                break;
            }
        }
        require(s.width&&s.height&&s.width<=65536&&s.height<=65536&&
                (p.packing==3||p.packing==5||p.packing==6||p.packing==8)&&p.meta.b.size()==4ull*s.height);
        s.depth=16;
        s.black={double(split)};
    }
    // Keep unpacked IIQ codes intact for sensor inspection. The two halves
    // of each row and column have independent signed offsets in sensor units.
    void correct_phase(){
        const bool horizontal=split_x&&split_x<s.width&&row_black.b.size()==4ull*s.height;
        const bool vertical=split_y&&split_y<s.height&&column_black.b.size()==4ull*s.width;
        if(!horizontal&&!vertical)return;
        auto offset=[](Data d,unsigned index){
            return int(std::bit_cast<std::int16_t>(std::uint16_t(d.word(index*2))));
        };
        std::vector<int> columns(2*s.width);
        if(vertical)for(unsigned x=0;x<s.width;++x){
            columns[x]=offset(column_black,2*x);
            columns[x+s.width]=offset(column_black,2*x+1);
        }
        rows(s.height,s.width,[&](unsigned first,unsigned last){
            for(unsigned y=first;y<last;++y){
                const int left=horizontal?offset(row_black,2*y):0;
                const int right=horizontal?offset(row_black,2*y+1):0;
                const auto* col=columns.data()+(y>=split_y?s.width:0);
                auto* line=s.samples.data()+std::size_t(y)*s.width;
                for(unsigned x=0;x<s.width;++x)
                    line[x]=std::uint16_t(std::clamp(int(line[x])-col[x]-(x<split_x?left:right),0,65535));
            }
        });
    }
    void leaf(const Ifd& root){
        info.model="Leaf";
        s.width=root.num(256);s.height=root.num(257);s.depth=root.num(258);
        p.packing=root.num(259);
        require(s.depth==16&&root.num(277)==1&&root.num(322)==s.width&&root.num(323)==s.height&&
                (p.packing==99||p.packing==1));
        p.stream=part(root.file.b,root.num(324),root.num(325));
        auto packets=root.field(34310).b;
        // The preview is an independent top-level packet after the camera profile.
        for(unsigned i=0;i<128&&packets.size()>=52&&text(packets.first(4))=="PKTS";++i){
            auto name=trimmed(packets.subspan(8,40));
            auto n=Data{packets}.get(48);
            if(n>packets.size()-52)break;
            if(name=="JPEG_preview_data"){preview(packets.subspan(52,n));break;}
            packets=packets.subspan(52+n);
        }
    }
    void parse_tiff(Bytes b){
        auto data=tiff(b);
        auto& count=info.entries;
        Ifd root(data,data.get(4),count),raw=root;
        info.model=root.str(272);
        s.orientation=root.num(274,1);
        p.le=data.le;
        if(info.format=="MOS")return leaf(root);
        if(info.format=="IIQ"){preview(root);return phase_one(data);}
        if(info.format=="DCS"){
            // The primary TIFF plane is a monochrome contact print. DCS 4xx
            // and EOS DCS put a 256-entry response curve just before the
            // three small display planes and the coded sensor in SubIFD 1.
            auto subs=root.field(330);
            require(subs.count()==2&&data.le&&data.get(4)==768&&subs.at(1)==1280);
            Ifd sensor(data,subs.at(1),count);
            require(sensor.num(254)==0&&sensor.num(258)==8&&sensor.num(259,1)==1&&
                    sensor.num(262)==1&&sensor.num(277,1)==1&&sensor.num(273)>=2048);
            info.model=info.model.substr(0,info.model.find(' '));
            s.width=sensor.num(256);s.height=sensor.num(257);
            p.stream=part(b,sensor.num(273),sensor.num(279));
            require(p.stream.size()==std::uint64_t(s.width)*s.height);
            for(unsigned i=0;i<256;++i)s.linear.push_back(std::uint16_t(data.word(1536+2*i)));
            require(!s.linear.front()&&s.linear.back()>255&&std::is_sorted(s.linear.begin(),s.linear.end()));
            p.packing=1;s.depth=std::bit_width(unsigned(s.linear.back()));
            return;
        }
        if(info.format=="KDC"){
            Ifd maker(data,root.num(0xfe00),count);
            s.width=maker.num(0xfa13);s.height=maker.num(0xfa14);
            require(s.width&&s.height&&s.width<=65536&&s.height<=65536&&s.width%2==0);
            const bool padded=s.height&1;
            s.height+=(s.height&1);
            s.depth=12;p.packing=1;
            auto gain=maker.field(0xfa12);
            if(gain.count()==3&&gain.step<=4)gains(gain.at(),gain.at(1),gain.at(2));
            auto end=root.num(513);
            auto n=std::size_t(s.width)*s.height*3/2;
            require(end>=n);
            // Later EasyShare bodies align the mosaic and the subsequent
            // JPEG independently. The TIFF private IFD ends in the preceding page.
            auto pos=end-n;
            if(padded){
                // Z990 uses an additional 8 KiB metadata area.
                if(root.num(330)==84684&&s.width==4016)pos=94208;
                else if(root.num(330)==72796&&(s.width==3664||s.width==4304))pos=86016;
                else unsupported();
            }
            require(pos<=end-n&&pos>=root.num(330));
            p.stream=part(b,pos,n);
            preview(root);
            return;
        }
        if(info.format=="RAW"){
            s.width=root.num(2);s.height=root.num(3);s.depth=root.num(10);
            p.packing=root.num(11);auto start=root.num(273);
            require(start<b.size());
            p.stream=part(b,start,std::min<std::size_t>(root.num(279),b.size()-start));
            gains(root.num(36),root.num(37),root.num(38));
            preview(root.field(46).b);
            return;
        }
        if(info.format=="RW2"||info.format=="RWL"){
            s.width=root.num(2);s.height=root.num(3);s.depth=root.num(10);
            p.version=root.num(45);p.packing=root.num(11);
            // Older RW2/RWL variants can describe the packed raster by
            // one standard TIFF strip. Version 8 uses file-relative
            // stripe tables and still needs its original locator.
            auto pos=root.num(280);
            if(!pos&&p.version!=8){
                pos=root.num(273);
                require(pos>=8&&root.num(278,s.height)>=s.height&&root.num(279)&&
                        !root.field(324)&&!root.field(325));
                p.stream=part(b,pos,root.num(279));
            }else{
                require(pos&&pos<b.size());
                p.stream=b.subspan(pos);
            }
            if(p.version==8){
                p.header=pos;p.stream=b;
                for(unsigned i=0;i<p.stripes.size();++i)p.stripes[i]=root.field(0x40+i);
            }
            gains(root.num(36),root.num(37),root.num(38));
            try{preview(root.field(46).b);}catch(const std::runtime_error&){/* Optional JpgFromRaw. */}
            if(info.preview.empty())preview(root);
            return;
        }
        preview(root);
        auto subs=root.field(330);
        if(info.format=="NEF"&&info.model.starts_with("Nikon COOLSCAN ")){
            // The main directory is a 320 px contact print. The RGB scan
            // lives in a separate chunky SubIFD, without a Bayer mosaic.
            require(subs.count()==1);
            Ifd scan(data,subs.at(),count);
            auto depth=scan.field(258);
            require(depth.count()==3 && (depth.at()==8||depth.at()==16) &&
                depth.at(1)==depth.at() && depth.at(2)==depth.at() &&
                scan.num(259)==1 && scan.num(262)==2 && scan.num(277)==3 && scan.num(284,1)==1);
            s.width=scan.num(256);s.height=scan.num(257);s.depth=depth.at();
            s.orientation=scan.num(274,s.orientation);
            p.stream=part(b,scan.num(273),scan.num(279));p.packing=1;
            require(s.width&&s.height&&s.width<=32768&&s.height<=32768&&
                    p.stream.size()==3ull*s.width*s.height*(s.depth/8));
            return;
        }
        if(info.format=="ARW"&&info.model=="DSLR-A100"){
            auto pos=root.num(330);
            require(pos&&pos<b.size());
            s.width=3881;s.height=2608;s.depth=12;
            p.stream=b.subspan(pos);p.packing=32767;p.version=1;
            return;
        }
        require(subs.count()<=32);
        if(subs){
            // Multi-exposure PEF can store a full Bayer frame in IFD0.
            // Keep it on a resolution tie with later exposures.
            if(info.format!="PEF"||root.num(262)!=32803||!root.field(273))raw={};
            for(unsigned i=0;i<subs.count();++i){
                Ifd d(data,subs.at(i),count);
                preview(d);
                const bool sonyTiles=info.format=="ARW"&&d.num(259)==7&&d.field(324)&&d.field(325);
                if((d.num(262)==32803||info.format=="SRW"||(info.format=="ARW"&&d.num(262)==6))&&
                   (d.field(273)||sonyTiles)&&d.num(256)>raw.num(256))raw=d;
            }
        }
        s.width=raw.num(256);s.height=raw.num(257);
        if(info.format=="ARW"&&raw.num(262)==6){
            if(info.model=="ILCE-1M2"&&s.width==4608&&s.height==3072){
                auto xy=raw.field(50719);
                if(xy.count()==2&&xy.at()==xy.at(1)&&(xy.at()==6||xy.at()==8))sony_origin=xy.at();
            }
            auto depths=raw.field(258);
            require(raw.num(259)==7&&depths.count()==3);
            for(unsigned c=0;c<3;++c)require(depths.at(c)==15);
            s.depth=16;
        }else if(info.format=="MEF"){
            auto depth=raw.field(258);
            require(depth.count()==3&&depth.at()==12&&depth.at(1)==12&&depth.at(2)==12);
            s.depth=12;
        }else s.depth=raw.num(258);
        if(info.format=="DCR"){
            if(s.orientation==9)s.orientation=1; // DCS760C has no orientation measurement.
            if(raw.num(259)==7&&(info.model=="DCS560C"||info.model=="DCS520C")){
                // The TIFF GrayResponseCurve describes the display. Use
                // the sensor response curve in Kodak's private IFD.
                Ifd maker(data,root.num(0x8290),count);
                auto curve=maker.field(0x90d),cfa=raw.field(33422);
                require(s.depth==12&&raw.num(277)==1&&raw.num(278)==s.height&&
                        curve.step==2&&curve.count()==4096&&cfa.count()==4&&
                        cfa.at()==1&&cfa.at(1)==0&&cfa.at(2)==2&&cfa.at(3)==1);
                for(unsigned i=0;i<4096;++i)s.linear.push_back(std::uint16_t(curve.at(i)));
                require(s.linear.back()==4095&&std::is_sorted(s.linear.begin(),s.linear.end()));
                p.stream=part(b,raw.num(273),raw.num(279));p.packing=7;
                return;
            }
            require(s.depth==12&&raw.num(259)==65000&&raw.num(65000)==256&&raw.num(277)==1);
            p.packing=65000;
            // Kodak private IFD F800 supplies the code-to-linear conversion.
            if(!data.le&&data.get(4)>12&&data.get(8)>data.get(4)){
                auto table=Ifd(data,12,count).field(0x90d);
                if(table){
                    require(table.step==2&&(table.count()==1024||table.count()==4096));
                    for(unsigned i=0;i<table.count();++i)s.linear.push_back(std::uint16_t(table.at(i)));
                }
            }
            p.stream=part(b,raw.num(273),raw.num(279));
            tile_offsets=raw.field(65001);
            require(s.width<=65536&&s.height<=65536&&tile_offsets.step==4&&
                    tile_offsets.count()==std::size_t((s.width+255)/256)*s.height);
            return;
        }
        if(info.format=="3FR"||info.format=="FFF"){
            auto balance=[&](unsigned tag,Triple& out){
                auto field=root.field(tag);
                if(field.type!=5||field.count()!=3)return;
                Triple v{};
                for(unsigned i=0;i<3;++i){
                    const auto den=field.get(i*8+4);
                    if(!den)return;
                    v[i]=double(field.get(i*8))/den;
                    if(v[i]<.05||v[i]>8)return;
                }
                out=v;
            };
            balance(50728,s.camera.neutral);
            balance(50727,s.camera.analog);
            if(info.format=="3FR"){
                info.model=root.str(50708);
                if(info.model=="Hasselblad H4D"&&s.width==9044)p.version=2;
            }
            else p.version=1;
            if(raw.num(259)==1&&s.depth==16){
                if(raw.field(273).count()>1){
                    require(s.width<=65536);
                    p.packing=1;
                    return sensor_strips(raw,s.width*2);
                }
                require(raw.num(279)==2ull*s.width*s.height);
                p.stream=part(b,raw.num(273),raw.num(279));p.packing=1;return;
            }
            require(raw.num(259)==7&&s.depth==16&&raw.num(273)<b.size());
            p.packing=7;
            // Digital backs may report the uncompressed count. When the
            // stored extent ends exactly at EOI, exclude trailing TIFF data.
            p.stream=b.subspan(raw.num(273));
            auto bytes=raw.num(279);
            if(bytes>=4&&bytes<=p.stream.size()&&p.stream[bytes-2]==255&&p.stream[bytes-1]==217)
                p.stream=p.stream.first(bytes);
            return;
        }
        if(info.format=="SR2")p.le=false;
        p.packing=raw.num(259);
        if(info.format=="ARW"&&p.packing==32766){
            auto cfa=raw.field(33422),black=raw.field(0x7310);
            require(s.depth==14&&raw.num(0x7000)==6&&raw.num(262)==32803&&
                    cfa.count()==4&&!cfa.at()&&cfa.at(1)==1&&cfa.at(2)==1&&cfa.at(3)==2&&
                    raw.num(50717)==16383&&black.step==2&&black.count()==4);
            for(unsigned i=0;i<4;++i)require(black.at(i)==black.at()&&black.at(i)<16383);
            s.black={double(black.at())};
        }
        if(info.format=="ARW"&&s.depth==8&&p.packing==32767)s.depth=12;
        if(info.format=="ARW"&&p.packing==7){
            if(raw.num(322)!=512||raw.num(323)!=512||s.width%512||s.height%512)unsupported();
            tile_offsets=raw.field(324);tile_sizes=raw.field(325);
            require(tile_offsets.count()==std::size_t(s.width/512)*(s.height/512)&&tile_sizes.count()==tile_offsets.count());
            if(raw.num(262)!=6)s.depth=14;
        }
        auto offsets=raw.field(273),sizes=raw.field(279);
        // Some lossless ARW writers omit the redundant encompassing
        // strip. The tile table alone then describes all sensor extents.
        const bool tilesOnly=tile_offsets&&!offsets&&!sizes;
        require(tilesOnly||(offsets&&sizes.count()==offsets.count()&&offsets.count()<=32768));
        if(offsets.count()>1 && s.width<=65536 && s.width%2==0){
            if(info.format=="ERF" && p.packing==32769 && s.depth==12 && s.width%10==0)
                return sensor_strips(raw,s.width/10*16);
            if(info.format=="MEF" && p.packing==1 && s.depth==12 && sizes.at()==
               std::uint64_t(s.width)*3/2*std::min(s.height,raw.num(278,s.height)))
                return sensor_strips(raw,s.width*3/2);
            if(info.format=="SR2" && p.packing==1 && s.depth==14){
                try{sony_gains(root,s,info.entries);}catch(const std::runtime_error&){}
                return sensor_strips(raw,s.width*2);
            }
        }
        if(info.format=="ORF"&&s.depth==12&&offsets.count()>1&&(s.height&1))++s.height;
        std::size_t start=tilesOnly?b.size():offsets.at(),end=tilesOnly?0:start;
        for(unsigned i=0;i<offsets.count();++i){
            if(info.format=="ORF"&&s.depth==12&&i&&i*2==offsets.count()){
                require(offsets.at(i)>=end&&offsets.at(i)-end<4096&&end-start==std::size_t(s.width)*s.height*3/4);
                p.header=unsigned(offsets.at(i)-end);
                end=offsets.at(i);
            }
            require(offsets.at(i)==end);
            end+=sizes.at(i);
            require(end<=b.size());
        }
        if(info.format=="ORF"&&p.header&&end-start+s.width*3/2==std::size_t(s.width)*s.height*3/2+p.header)
            end+=s.width*3/2;
        if(!tilesOnly)p.stream=part(b,start,end-start);
        // Early D100 firmware advertises compressed NEF even for packed
        // 12-bit groups. Six photosites per line are outside ImageWidth.
        if(info.format=="NEF"&&info.model=="NIKON D100"&&s.depth==12&&
           s.width==3034&&s.height==2024&&p.packing==34713&&p.stream.size()==4864u*s.height){
            s.width=3040;p.packing=32769;
        }
        if(tile_offsets){
            std::vector<std::pair<unsigned,unsigned>> ranges;
            for(unsigned i=0;i<tile_offsets.count();++i){
                auto a=tile_offsets.at(i),len=tile_sizes.at(i);
                require(a>=8&&a<b.size()&&len&&len<=b.size()-a);
                if(tilesOnly){
                    start=std::min<std::size_t>(a,start);
                    end=std::max<std::size_t>(a+len,end);
                }else require(a>=start&&a<end&&len<=end-a);
                ranges.emplace_back(a,a+len);
            }
            std::sort(ranges.begin(),ranges.end());
            for(unsigned i=1;i<ranges.size();++i)require(ranges[i-1].second<=ranges[i].first);
            tile_base=unsigned(start);
            p.stream=part(b,start,end-start);
        }
        if(info.format=="ARW"&&p.packing==32767&&info.model.starts_with("DSLR-A")&&
           p.stream.size()!=std::size_t(s.width)*s.height&&
           !(s.depth==12&&2*p.stream.size()==std::uint64_t(s.width)*s.height*3)){s.height+=8;p.version=1;}
        if(info.format=="MEF"||info.format=="ERF")return;
        if(info.format=="SR2"){
            try{sony_gains(root,s,info.entries);}catch(const std::runtime_error&){}
            return;
        }
        maker_note(root,raw);
    }
    void fuji(Bytes b){
        Data f{b};
        info.model=trimmed(part(b,28,32));
        const auto start=f.get(84),length=f.get(88);
        if(start>=108&&start<b.size()&&length<=b.size()-start)preview(b.subspan(start,length));
        if(info.preview.size()>18&&text(info.preview.subspan(6,4))=="Exif"){
            // The RAF sensor directory is independent of the optional
            // JPEG. Do not borrow its budget or orientation on failure.
            try{
                Data ex=tiff(info.preview.subspan(12));
                unsigned entries=0;
                auto orientation=Ifd(ex,ex.get(4),entries).num(274,1);
                if(orientation>=1&&orientation<=8)s.orientation=orientation;
            }catch(const std::runtime_error&){}
        }
        auto region=part(b,f.get(100),f.get(104));
        if(!text(region).starts_with("II")){
            Data meta{part(b,f.get(92),f.get(96))};
            auto count=meta.get(0);
            require(count<=1024);
            info.entries+=count;
            std::size_t pos=4;
            for(unsigned k=0;k<count;++k){
                auto id=meta.word(pos),len=meta.word(pos+2);
                Data field{part(meta.b,pos+4,len)};
                pos+=len+4;
                if(id==0x100){s.height=field.word(0);s.width=field.word(2);}
                if(id==0x2ff0)gains(field.word(2),field.word(0),field.word(6));
            }
            p.le=info.model!="FinePixS2Pro"&&info.model!="DBP for GX680";
            if(info.model=="FinePix F700"){
                // The primary exposure occupies alternating rows across
                // the two contiguous sensor extents in the RAF header.
                require(f.get(128)==f.get(100)+s.width*2&&f.get(132)==region.size());
                region=part(b,f.get(100),2*region.size());
            }
            p.stream=region;s.depth=16;p.packing=1;
            return;
        }
        Data t=tiff(region);
        Ifd root(t,t.get(4),info.entries),d(t,root.num(0xf000),info.entries);
        s.width=d.num(0xf001);s.height=d.num(0xf002);s.depth=d.num(0xf003);
        p.packing=d.num(0xf004);p.le=true;p.version=d.num(0xf006);
        p.stream=part(region,d.num(0xf007),d.num(0xf008));
        auto gain=d.field(0xf00e),black=d.field(0xf00a);
        if(gain.count()>=3)gains(gain.at(1),gain.at(),gain.at(2));
        if(black)s.black={double(black.at())};
    }
    void canon(Bytes);
    Layout()=default;
    void embedded(Bytes b){
        require(b.size()<=256u*1024*1024);
        info.format=has_cr2_signature(b)?"CR2":has_dng_signature(b)?"DNG":identify(b);
        if(info.format.empty())unsupported();
        if(info.format=="RAF")fuji(b);
        else if(info.format=="CR3")canon(b);
        else if(info.format=="ORF"||info.format=="RW2"||info.format=="RWL")parse_tiff(b);
        else{
            auto file=tiff(b);
            Ifd root(file,file.get(4),info.entries);
            info.model=root.str(272);
            s.orientation=root.num(274,1);
            auto visit=[&](const Ifd& d){
                preview(d);
                auto codec=d.num(259);
                if((codec==6||codec==7)&&d.num(262)!=32803&&d.num(262)!=34892)
                    preview(d,273,279);
            };
            visit(root);
            // Some Pentax files place the main JPEG after tens of MiB
            // of raw data. Their smaller preview lies inside the MakerNote.
            if((info.format=="PEF"||info.format=="DNG")&&root.num(34665)){
                try{
                    Ifd exif(file,root.num(34665),info.entries);
                    auto note=exif.field(37500).b;
                    if(note.size()>10&&text(note.first(6))=="PENTAX"){
                        Ifd maker(Data{note,file.le},10,info.entries);
                        preview(part(note,maker.num(4),maker.num(3)));
                    }
                }catch(const std::runtime_error&){}
            }
            auto subs=root.field(330);
            require(subs.count()<=32);
            for(unsigned i=0;i<subs.count();++i){
                // A bounded PEF prefix omits later sensor directories.
                if(info.format=="PEF"&&subs.at(i)>=b.size())continue;
                visit(Ifd(file,subs.at(i),info.entries));
            }
            for(unsigned pos=root.next,i=0;pos&&i<3;++i){
                Ifd next(file,pos,info.entries);visit(next);pos=next.next;
            }
        }
        require(s.orientation>=1&&s.orientation<=8&&!info.preview.empty());
        info.orientation=info.preview_orientation=s.orientation;
        info.width=info.crop_width=info.preview_width;
        info.height=info.crop_height=info.preview_height;
    }
    // CIFF directories store offsets relative to their containing heap.
    // Only traverse nested heaps, never image bytes or inline values.
    void ciff(Bytes heap,unsigned depth){
        require(depth<=8&&heap.size()>=6);
        Data d{heap,true};
        auto start=d.get(heap.size()-4);
        auto count=d.word(start);
        require(count<=4096-info.entries&&start+2u+10u*count<=heap.size()-4);
        info.entries+=count;
        for(unsigned i=0;i<count;++i){
            unsigned j=start+2+i*10,t=d.word(j);
            if(t&0xc000)continue;
            unsigned n=d.get(j+2),off=d.get(j+6);
            auto value=part(heap,off,n);
            Data item{value,true};
            if((t&0x3800)==0x2800||(t&0x3800)==0x3000){
                require(off<=start&&n<=start-off);
                ciff(value,depth+1);
            }else if(t==0x2005){
                require(p.stream.empty()&&n>514);
                p.stream=value;
            }else if(t==0x2007)preview(value);
            else if(t==0x2008)info.small_preview=value;
            else if(t==0x080a){
                require(text(value).starts_with(Text("Canon\0",6)));
                auto model=text(value.subspan(6));
                info.model=model.substr(0,model.find('\0'));
            }else if(t==0x1031){
                s.width=item.word(2);s.height=item.word(4);
            }else if(t==0x1810){
                int rotation=int(item.get(12));
                s.orientation=rotation==90?6:rotation==270||rotation==-90?8:rotation==180?3:1;
            }else if(t==0x1835){
                require(n>=16&&item.get(0)<=2&&item.get(8)==514);
                p.version=item.get(0);p.packing=1;
            }
        }
    }
    const Flat* flat=nullptr;
    std::uint16_t flat_sample(const std::uint8_t* row,unsigned x)const{
        const unsigned value=flat->read(row,x);
        return s.linear.empty()?std::uint16_t(value):s.linear[value];
    }
    void init_flat(Bytes b){
        const auto& a=*flat;
        info.model=a.model;
        s.directional=true;
        info.width=s.width=a.width;info.height=s.height=a.height;
        info.crop_width=s.w=a.w;info.crop_height=s.h=a.h;
        s.left=s.x=a.x;s.top=s.y=a.y;s.right=a.x+a.w;s.bottom=a.y+a.h;
        info.channels=s.channels=1;info.bayer=s.bayer=true;
        info.orientation=info.preview_orientation=1;
        info.depth=s.depth=(a.yuv()||a.packing==Storage::kodak)?16:a.packing==Storage::ten?10:a.depth;
        info.reduced_width=s.w/2;info.reduced_height=s.h/2;
        info.work_pixels=s.width*s.height;
        s.black={double(a.black)};s.white.fill(a.white);
        for(unsigned k=0;k<4;++k)s.pattern[k]=unsigned(a.phase[k]-'0');
        p.stream=b;
        if(a.yuv()||a.packing==Storage::kodak){
            // C603/C643 bare 8-bit Bayer uses a linear toe then logarithmic codes.
            s.linear.resize(256);
            for(unsigned i=0;i<256;++i)
                s.linear[i]=std::uint16_t(i<70?i*66.324:std::min(65535.,65536*std::exp((double(i)-255)*.0143098)));
        }
        if(a.yuv()){
            s.black.assign(3,0);
            info.bayer=s.bayer=false;info.channels=s.channels=3;
            return;
        }
        if(a.xyz[0]){
            s.camera.matrix=true;
            for(unsigned k=0;k<9;++k)s.camera.color[0][k]=a.xyz[k]/10000.;
        }else{
            // There is no maker note. Estimate a neutral from unclipped
            // complete quads. Use the same grid for the shell and the viewer.
            Triple sum{};
            for(unsigned y=16;y+1<s.h;y+=64)for(unsigned x=16;x+1<s.w;x+=64){
                auto row=b.data()+(s.y+y)*a.stride();
                unsigned q[4];bool good=true;
                for(unsigned k=0;k<4;++k){
                    q[k]=flat_sample(row+(k/2)*a.stride(),s.x+x+k%2);
                    if(q[k]<=a.black||q[k]>=a.white*95/100)good=false;
                }
                if(good)for(unsigned k=0;k<4;++k)sum[s.pattern[k]]+=q[k]-a.black;
            }
            sum[1]*=.5;
            if(sum[1]>0&&sum[0]>sum[1]/4&&sum[0]<sum[1]*4&&sum[2]>sum[1]/4&&sum[2]<sum[1]*4)
                s.camera.neutral={sum[0]/sum[1],1.,sum[2]/sum[1]};
        }
    }
    Image flat_preview(unsigned edge)const{
        // Accumulate packed samples with only a reduced destination surface.
        const auto& a=*flat;
        const unsigned step=std::max(1u,std::max(s.w,s.h)/(2*std::clamp(edge,1u,4096u)));
        auto t=s;
        t.width=2*((s.w/2+step-1)/step);
        t.height=2*((s.h/2+step-1)/step);
        if(a.yuv()){
            t.w=t.right=t.width/=2;t.h=t.bottom=t.height/=2;
            t.samples.resize(std::size_t(t.width)*t.height*3);
            rows(t.height,s.w*step*2,[&](unsigned first,unsigned last){
                for(unsigned y=first;y<last;++y)for(unsigned x=0;x<t.w;++x){
                    const auto ey=std::min(s.h,2*(y+1)*step),ex=std::min(s.w,2*(x+1)*step);
                    std::uint64_t sum[3]{};
                    for(unsigned r=2*y*step;r<ey;++r)for(unsigned c=2*x*step;c<ex;++c){
                        auto v=a.rgb(p.stream,c,r,s.linear);
                        for(unsigned k=0;k<3;++k)sum[k]+=v[k];
                    }
                    const auto n=(ex-2*x*step)*(ey-2*y*step);
                    for(unsigned k=0;k<3;++k)t.samples[(y*t.w+x)*3+k]=std::uint16_t((sum[k]+n/2)/n);
                }
            });
            t.linear.clear();
            return render(t);
        }
        t.samples.resize(std::size_t(t.width)*t.height);
        rows(t.height/2,s.w*step*2,[&](unsigned first,unsigned last){
            for(unsigned y=first;y<last;++y)for(unsigned x=0;x<t.width/2;++x){
                const auto endY=std::min(s.h/2,(y+1)*step),endX=std::min(s.w/2,(x+1)*step);
                std::uint64_t total[4]{};
                for(unsigned r=y*step;r<endY;++r){
                    auto row=p.stream.data()+(s.y+2*r)*a.stride();
                    for(unsigned c=x*step;c<endX;++c)for(unsigned k=0;k<4;++k)
                        total[k]+=flat_sample(row+(k/2)*a.stride(),s.x+2*c+k%2);
                }
                const auto n=(endY-y*step)*(endX-x*step);
                for(unsigned k=0;k<4;++k)t.samples[(2*y+k/2)*t.width+2*x+k%2]=std::uint16_t((total[k]+n/2)/n);
            }
        });
        return render_bayer_thumbnail(t,std::max(t.width,t.height));
    }
    explicit Layout(Bytes b){
        require(b.size()<=256u*1024*1024);
        info.format=identify(b);
        if(info.format.empty())unsupported();
        if((info.format=="RAW"||info.format=="CRW"||info.format=="CR2")&&(flat=flat_sensor(b))){
            init_flat(b);
            return;
        }
        if(info.format=="RAW"&&b[0]=='K'){
            Data h{b,true};
            info.model="Kodak C603";
            info.width=info.crop_width=s.right=s.width=s.w=2864;
            info.height=info.crop_height=s.bottom=s.height=s.h=2152;
            info.channels=s.channels=1;info.bayer=s.bayer=true;
            info.orientation=info.preview_orientation=1;
            info.depth=s.depth=10;info.work_pixels=s.width*s.height;
            info.reduced_width=s.w/2;info.reduced_height=s.h/2;
            s.pattern={0,1,1,2};s.black={0};s.white.fill(1023);
            for(unsigned i=0;i<3;++i){
                const auto gain=h.get(100+4*i);
                require(gain>=8192 && gain<=8*65536);
                s.camera.neutral[i]=65536./gain;
            }
            s.linear.resize(256);
            for(unsigned i=0;i<256;++i)s.linear[i]=uint16_t(h.word(168+2*i));
            require(s.linear.front()==0&&s.linear.back()==1023&&std::is_sorted(s.linear.begin(),s.linear.end()));
            p.stream=b.subspan(3160);
            return;
        }
        if(info.format=="MDC"){
            info.model="RD 175";
            info.width=info.crop_width=s.right=s.width=s.w=1534;
            info.height=info.crop_height=s.bottom=s.height=s.h=986;
            info.channels=s.channels=1;info.bayer=s.bayer=true;
            info.orientation=info.preview_orientation=1;
            info.depth=s.depth=9;info.work_pixels=s.width*s.height;
            info.reduced_width=s.w/2;info.reduced_height=s.h/2;
            s.pattern={1,0,2,1};s.black={0};s.white.fill(510);
            p.stream=b.subspan(512);
            return;
        }
        if(info.format=="SRF"){
            require(b.size()>=862144+3360*2460*2);
            auto file=tiff(b);
            Ifd dir(file,file.get(4),info.entries);
            info.model=dir.str(272);
            info.width=s.width=3360;info.height=s.height=2460;
            info.orientation=info.preview_orientation=s.orientation=dir.num(274,1);
            require(s.orientation>=1&&s.orientation<=8);
            info.channels=s.channels=1;info.bayer=s.bayer=true;
            info.depth=s.depth=14;info.work_pixels=s.width*s.height;
            info.crop_width=s.w=3287;info.crop_height=s.h=2460;
            s.x=s.left=6;s.right=s.x+s.w;s.bottom=s.h;
            // The two green sites on the RGBE array have different spectral
            // responses. Match the emerald gain before interpolation.
            s.pattern={1,0,2,1};s.black_w=s.black_h=2;
            s.black={492,495,491,496};
            s.white.fill(16368);
            s.emerald_gain=1.26;
            if(dir.next)preview(Ifd(file,dir.next,info.entries));
            p.stream=b;
            return;
        }
        if(info.format=="RAF")fuji(b);
        else if(info.format=="CR3")canon(b);
        else if(info.format=="CRW"){
            require(Data{b,true}.get(2)==26);
            ciff(b.subspan(26),0);
            if(info.model=="Canon PowerShot Pro70"||info.model=="Canon PowerShot G1"){
                const bool pro=info.model=="Canon PowerShot Pro70";
                if(pro){
                    require(!p.packing&&p.stream.size()==1986560);
                    s.width=1552;s.height=1024;
                }else require(p.packing==1&&s.width==2144&&s.height==1560);
                info.width=s.width;info.height=s.height;
                info.channels=s.channels=1;info.depth=s.depth=10;
                s.left=s.x=pro?0:4;s.top=s.y=pro?0:8;
                info.crop_width=s.w=pro?1536:2048;info.crop_height=s.h=pro?1024:1536;
                s.right=s.x+s.w;s.bottom=s.y+s.h;
                info.reduced_width=s.w/2;info.reduced_height=s.h/2;
                info.orientation=info.preview_orientation=s.orientation;
                s.black={pro?34.:31.};s.white.fill(1023);
                info.work_pixels=s.width*s.height;
                return;
            }
            require(p.packing==1);
            s.depth=info.model=="Canon PowerShot S30"||info.model=="Canon PowerShot S40"||
                    info.model=="Canon PowerShot G2"?10:12;
        }
        else if(info.format=="MRW")minolta(b);
        else parse_tiff(b);
        const bool smallNef=info.format=="NEF"&&
            ((info.model=="NIKON D810"&&s.width==3680&&s.height==2456)||
             (info.model=="NIKON D4S"&&s.width==2464&&s.height==1640))&&s.depth==12&&p.packing==34713&&p.stream.size()==3ull*s.width*s.height;
        if(smallNef||(info.format=="NEF"&&info.model.starts_with("Nikon COOLSCAN "))){
            require(s.orientation>=1&&s.orientation<=8&&std::uint64_t(s.width)*s.height<=32u*1024*1024);
            info.width=info.crop_width=s.right=s.w=s.width;
            info.height=info.crop_height=s.bottom=s.h=s.height;
            info.orientation=info.preview_orientation=s.orientation;
            info.channels=s.channels=3;info.depth=s.depth;info.compression=p.packing;
            info.work_pixels=s.width*s.height;
            s.white.fill(smallNef?16383:65535);s.black={0,0,0};
            if(smallNef){
                s.camera.matrix=true;
                if(info.model=="NIKON D4S")s.camera.color[0]={.8598,-.2848,-.0857,-.5618,1.3606,.2195,-.1002,.1773,.7137};
                else s.camera.color[0]={.9369,-.3195,-.0791,-.4488,1.243,.2301,-.0893,.1796,.6872};
            }
            return;
        }
        require(s.width&&s.height&&s.depth>=10&&s.depth<=16&&s.orientation>=1&&s.orientation<=8);
        const bool highRes=info.format=="3FR"||info.format=="RW2"||info.format=="IIQ"||info.format=="MOS"||info.format=="RAF"||info.format=="ORF"||info.format=="FFF";
        const bool lumixMulti=info.format=="RW2"&&info.model=="DC-S1RM2"&&p.version==8&&
            s.width==16296&&s.height==10856&&s.depth==14;
        const auto ceiling=lumixMulti?169u:info.format=="IIQ"?150u:highRes?112u:64u;
        require(!p.stream.empty()&&std::uint64_t(s.width)*s.height<=ceiling*1024*1024);
        auto match=std::find_if(std::begin(profiles),std::end(profiles),[&](const Profile& a){
            // The same Sony tile dimensions can contain Bayer or reduced 4:2:2.
            if(info.format=="ARW"&&a.model=="ILCE-7M5"&&
               ((a.width%512!=0)!=(p.packing==32766)))return false;
            if(info.format=="ARW"&&((a.phase=="422")!=(s.depth==16&&p.packing==7)))return false;
            return info.format==a.format&&info.model==a.model&&s.width==a.width&&s.height==a.height;
        });
        Profile alternate{};
        if(match==std::end(profiles)&&(info.format=="RW2"||info.format=="RWL")){
            auto mode=std::find_if(std::begin(crops),std::end(crops),[&](const CropMode& c){
                return c.width==s.width&&c.height==s.height&&c.version==p.version&&
                       c.depth==s.depth&&c.model==info.model;
            });
            if(mode!=std::end(crops)){
                auto original=std::find_if(std::begin(profiles),std::end(profiles),[&](const Profile& a){
                    return a.format==info.format&&a.model==mode->model&&a.phase.size()==4;
                });
                if(original==std::end(profiles))unsupported();
                alternate=*original;
                alternate.width=s.width;
                alternate.height=alternate.h=s.height;
                alternate.x=alternate.y=0;
                alternate.w=mode->active;
                match=&alternate;
            }
        }
        if(match==std::end(profiles))unsupported();
        auto& a=*match;
        s.directional=a.phase.size()==4;
        s.left=s.x=a.x;s.top=s.y=a.y;s.w=a.w;s.h=a.h;
        // Same storage geometry, two different margins on the reduced
        // 4:2:2 stream. Only these known even origins are admitted.
        if(sony_origin)s.x=s.y=s.left=s.top=sony_origin;
        s.right=s.x+s.w;s.bottom=s.y+s.h;
        require(s.w>=6&&s.h>=6&&s.right<=s.width&&s.bottom<=s.height);
        s.bayer=true;s.channels=1;
        info.xtrans=a.phase.size()==36;
        if(a.phase=="422"){
            require(s.depth==16&&p.packing==7);
            s.bayer=false;s.channels=4;s.black.assign(4,a.black);
        }else if(a.phase=="6")s.bayer=false;
        else if(a.phase.size()==16){
            info.super_ccd=s.super_ccd=true;
            for(unsigned i=0;i<16;++i)s.diamond[i]=unsigned(a.phase[i]-'0');
            s.double_width=s.diamond[1]==2;
            if(s.double_width)s.w*=2;else s.h*=2;
            if(info.model=="FinePixS2Pro")s.orientation=6;
        }else if(info.xtrans){
            s.xtrans=true;
            for(unsigned i=0;i<36;++i)s.mosaic6[i]=unsigned(a.phase[i]-'0');
        }else{
            require(a.phase.size()==4);
            for(unsigned i=0;i<4;++i)s.pattern[i]=unsigned(a.phase[i]-'0');
        }
        if((info.format=="PEF"||info.format=="ORF")&&s.black.size()==4){
            const auto levels=s.black;
            if((a.phase=="0112"||a.phase=="2110")&&std::ranges::all_of(levels,[&](double b){return b<a.white;})){
                s.black_w=s.black_h=2;
                if(a.phase=="2110")std::swap(s.black[0],s.black[3]);
            }else s.black={double(a.black)};
        }
        capture_levels(s,info.format,info.model,a.black,a.white);
        s.half_pitch_x=info.format=="NEF"&&info.model=="NIKON D1X";
        if(info.format=="RAF"&&info.model.starts_with("GFX")&&s.depth==16){
            if(info.model=="GFX 100")s.black={256};
            s.white.fill(65535);
        }else if(info.format=="DCS")s.white.fill(s.linear.back());
        else if(info.format=="ARW"&&info.model=="ILME-FX2"&&p.packing==32767)s.white.fill(16380);
        s.camera.matrix=std::any_of(a.xyz.begin(),a.xyz.end(),[](int v){return v!=0;});
        for(unsigned i=0;i<9;++i)s.camera.color[0][i]=a.xyz[i]/10000.;
        info.width=s.width;info.height=s.height;info.depth=s.depth;info.channels=s.channels;info.bayer=s.bayer;
        info.orientation=s.orientation;info.preview_orientation=info.model=="FinePixS2Pro"?1:s.orientation;info.compression=p.packing;
        info.crop_width=s.w;info.crop_height=s.half_pitch_x?s.h*2:s.h;
        if(info.model=="NIKON D100"||info.format=="FFF"||info.format=="IIQ"||info.format=="DCR"||info.format=="DCS"||info.format=="MOS"||info.format=="RAW"||info.format=="KDC"||
           info.format=="3FR"||info.format=="MEF"||info.format=="MRW"||info.format=="ERF"){
            info.reduced_width=s.width/2;info.reduced_height=s.height/2;
        }
        info.work_pixels=std::max(std::uint64_t(s.width)*s.height,std::uint64_t(info.crop_width)*info.crop_height);
    }
    void unpack();
    void unpack_phase();
    bool shift_pef(Bytes b);
    void unpack_kodak();
};
// Single-shot Canon ISOBMFF: one sample per track. Follow declared box
// lengths and chunk offsets, never search the file for image signatures.
struct Boxes{
    Bytes remaining;
    unsigned& budget;
    Text type;
    Bytes body;
    bool next(){
        if(remaining.empty())return false;
        require(++budget<=4096);
        Data d{remaining};
        std::size_t n=d.get(0),header=8;
        type=text(part(remaining,4,4));
        if(n==1){require(!d.get(8));n=d.get(12);header=16;}
        if(!n)n=remaining.size();
        require(n>=header&&n<=remaining.size());
        body=remaining.subspan(header,n-header);
        remaining=remaining.subspan(n);
        return true;
    }
    Bytes child(Text wanted,unsigned skip=0)const{
        require(skip<=body.size());
        Boxes children{body.subspan(skip),budget,{},{}};
        while(children.next())if(children.type==wanted)return children.body;
        return {};
    }
};
// Both the full reader and the bounded thumbnail index use the same
// single-sample contract. A chunk offset is file-relative in either width.
static std::pair<unsigned,unsigned> canon_sample(const Boxes& table){
    Data sizes{table.child("stsz")},wide{table.child("co64")},narrow{table.child("stco")};
    if(sizes.b.empty()||sizes.get(8)!=1||wide.b.empty()==narrow.b.empty())return {};
    const bool use64=!wide.b.empty();
    const auto& offsets=use64?wide:narrow;
    if(offsets.get(4)!=1||(use64&&offsets.get(8)))return {};
    return {offsets.get(use64?12:8),sizes.get(4)?sizes.get(4):sizes.get(12)};
}
void Layout::canon(Bytes b){
    unsigned budget=0;
    Boxes top{b,budget,{},{}};
    Bytes moov;
    std::vector<Bytes> media;
    while(top.next()){
        if(top.type=="moov"){require(moov.empty());moov=top.body;}
        if(top.type=="mdat"&&!top.body.empty()){
            media.push_back(top.body);
            // Some exports append a text line ending outside the final
            // media box. Keep all sample offsets bounded by mdat itself.
            if(text(top.remaining)=="\n"||text(top.remaining)=="\r\n")break;
        }
    }
    require(!moov.empty()&&!media.empty());
    Boxes box{moov,budget,{},{}};
    while(box.next()){
        if(box.type=="uuid"){
            if(box.body.size()<16||Data{box.body}.get(0)!=0x85c0b687)continue;
            auto t=tiff(box.child("CMT1",16));
            Ifd root(t,t.get(4),info.entries);
            info.model=root.str(272);
            s.orientation=root.num(274,1);
        }
        if(box.type!="trak")continue;
        auto table=box;
        for(Text name:{"mdia","minf","stbl"})table.body=table.child(name);
        const auto [start,n]=canon_sample(table);
        if(!n)continue;
        // A C-RAW track, Dual Pixel companion, preview and capture
        // metadata need not live in the last mdat. Never join across boxes.
        auto end=std::upper_bound(media.begin(),media.end(),start,[&](unsigned off,Bytes data){
            return off<std::size_t(data.data()-b.data());
        });
        require(end!=media.begin());
        const auto mdat=*std::prev(end);
        auto sample=part(mdat,start-std::size_t(mdat.data()-b.data()),n);
        table.body=table.child("stsd");
        auto craw=table.child("CRAW",8);
        if(craw.empty()){
            if(table.child("CTMD",8).empty())continue;
            for(unsigned i=0;i<64&&sample.size()>=12;++i){
                Data entry{sample,true};
                unsigned len=entry.get(0);
                require(len>=12&&len<=sample.size());
                if(entry.word(4)==8&&len>28&&entry.word(16)==0x927c){
                    Data t=tiff(sample.subspan(20,len-20));
                    auto color=Ifd(t,t.get(4),info.entries).field(0x4001);
                    if(color.count()>=109){
                        unsigned idx=color.at()>=34?105:color.at()>=32?85:71;
                        const double g1=color.at(idx+1),g2=color.at(idx+2);
                        const double green=(g2>.8*g1&&g2<1.2*g1)?(g1+g2)*.5:g1;
                        gains(color.at(idx),green,color.at(idx+3));
                    }
                    break;
                }
                sample=sample.subspan(len);
            }
            continue;
        }
        table.body=craw;
        if(!table.child("JPEG",82).empty()){preview(sample);continue;}
        Data cmp{table.child("CMP1",82)};
        if(cmp.b.size()<32)continue;
        unsigned w=cmp.get(8),h=cmp.get(12);
        // HDR PQ files have a reduced Bayer track even without a JPEG.
        // Version 1 carries predictive CRX, version 2 wavelet C-RAW.
        const bool reducedSize=w>=512&&h>=384&&w<=4096&&h<=3072&&!(w%4||h%4);
        if(reducedSize&&cmp.get(16)==w&&cmp.get(20)==h&&cmp.b[24]==14&&cmp.b[25]==0x40&&
           ((cmp.b[26]==3&&cmp.word(4)==0x200)||(!cmp.b[26]&&cmp.word(4)==0x100))){
            reduced.stream=sample;reduced.tile_width=w;reduced.header=cmp.get(28);
            reduced.version=cmp.b[26];reduced.packing=0x40;
            info.reduced_width=w;info.reduced_height=h;
        }
        if(std::uint64_t(w)*h<=std::uint64_t(s.width)*s.height)continue;
        s.width=w;s.height=h;s.depth=cmp.b[24];
        p.tile_width=cmp.get(16);p.header=cmp.get(28);
        p.version=cmp.b[26]&15;p.packing=cmp.b[25];
        require(cmp.get(20)==h&&(cmp.word(4)==0x100||cmp.word(4)==0x200));
        p.stream=sample;
    }
}
// Sv2 stores a shared precision for eight sites and separate dynamic
// ranges for the two CFA phases. State restarts at each row, so the two
// halves of the back need no inter-thread synchronization.
static void phase_sv2(Bits& bits,std::span<std::uint16_t> out){
    require(bits.read(16)==3&&bits.read(16)==1);
    unsigned range[2]{12,12};
    for(unsigned x=0;x<out.size();x+=8){
        const unsigned count=std::min(8u,unsigned(out.size())-x);
        unsigned precision=0;
        if(count==8){
            if(x)for(auto& n:range){
                const auto z=bits.zeros(7);
                if(z==0)n+=bits.read(1);
                else if(z==1)--n;
                else if(z>=6)n=z+5;
                else{
                    constexpr unsigned absolute[]{6,5,4,7,9,8,3,10};
                    n=absolute[2*(z-2)+bits.read(1)];
                }
                require(n>=1&&n<=12);
            }
            // The first group starts with a single flag, then eight absolute sites.
            precision=(bits.read(1)||x==0)?3:4+bits.read(2);
        }
        for(unsigned j=0;j<count;++j){
            const unsigned n=range[j&1];
            int value;
            if(count!=8||n==12)value=int(bits.read(14));
            else{
                // Consume the shared precision even when this phase has fewer
                // significant bits. Dropping padding here desynchronizes the row.
                int diff=int((bits.read(precision)<<n)>>precision)-(1<<(n-1));
                value=int(out[x+j-2]>>2)+diff+1;
                require(unsigned(value)<16384);
            }
            out[x+j]=static_cast<std::uint16_t>(4*value);
        }
    }
}
// Independent row streams of MSB-first codes stored in little-endian words.
// Each group of eight samples selects separate even/odd residual widths.
void Layout::unpack_phase(){
    constexpr unsigned widths[]{8,7,6,9,11,10,5,12,14,13};
    // The two sensor halves can be written in opposite row order.
    std::vector<unsigned> offsets(s.height),ends(s.height);
    for(unsigned y=0;y<s.height;++y)offsets[y]=y;
    std::sort(offsets.begin(),offsets.end(),[&](auto a,auto b){return p.meta.get(a*4)<p.meta.get(b*4);});
    for(unsigned i=0;i<s.height;++i)
        ends[offsets[i]]=i+1<s.height?p.meta.get(offsets[i+1]*4):unsigned(p.stream.size());
    rows(s.height,s.width,[&](unsigned first,unsigned last){
        std::vector<std::uint8_t> bytes;
        for(unsigned y=first;y<last;++y){
            auto start=p.meta.get(y*4);
            auto end=ends[y];
            require(start<end&&end<=p.stream.size()&&(end-start)%4==0&&end-start<=s.width*4+64);
            bytes.resize(end-start);
            for(unsigned i=0;i<bytes.size();++i)bytes[i]=p.stream[start+(i^3)];
            Bits bits(bytes);
            if(p.packing==6){
                phase_sv2(bits,std::span(s.samples).subspan(std::size_t(y)*s.width,s.width));
                continue;
            }
            unsigned len[2]{};
            int prev[2]{};
            for(unsigned x=0;x<s.width;++x){
                if(x>=s.width/8*8)len[0]=len[1]=14;
                else if(!(x%8)){
                    for(auto& width:len){
                        auto z=bits.zeros(5);
                        if(z)width=widths[2*(z-1)+bits.read(1)];
                        require(width!=0);
                    }
                }
                auto k=x%2;
                if(len[k]==14)prev[k]=int(bits.read(16));
                else prev[k]+=int(bits.read(len[k]))+1-(1<<(len[k]-1));
                require(unsigned(prev[k])<=65535);
                unsigned sample=unsigned(prev[k]);
                if(p.packing==5&&sample<256)sample=unsigned(sample*sample/3.969+.5);
                s.samples[y*s.width+x]=static_cast<std::uint16_t>(sample*(p.packing==8?1:4));
            }
        }
    });
}
// Kodak DCR 65000 uses at most 256 photosites per independently indexed
// block. Nibble widths precede a low-bit-first stream of big-endian words.
void Layout::unpack_kodak(){
    auto columns=(s.width+255)/256;
    rows(s.height,s.width,[&](unsigned first,unsigned last){
        for(unsigned y=first;y<last;++y)for(unsigned col=0;col<columns;++col){
            auto block=y*columns+col;
            auto end=tile_offsets.at(block),start=block?tile_offsets.at(block-1):0;
            require(end>start&&end<=p.stream.size()&&end-start<=1024);
            Data data{part(p.stream,start,end-start)};
            auto n=std::min(256u,s.width-col*256);
            auto out=s.samples.data()+y*s.width+col*256;
            auto padded=(n+3)&~3u;
            auto codes=part(data.b,0,padded/2);
            bool absolute=std::any_of(codes.begin(),codes.end(),[](unsigned v){return (v>>4)>12||(v&15)>12;});
            if(absolute){
                for(unsigned i=0;i<n;i+=8){
                    unsigned high[2]{};
                    for(unsigned j=0;j<6;++j){
                        auto v=data.word(i/8*12+2*j);
                        high[j/3]=high[j/3]*16+(v>>12);
                        if(i+2+j<n)out[i+2+j]=std::uint16_t(v&4095);
                    }
                    out[i]=std::uint16_t(high[0]);
                    if(i+1<n)out[i+1]=std::uint16_t(high[1]);
                }
                continue;
            }
            unsigned pos=padded/2,bits=0,cache=0;
            int pred[2]{};
            if(padded%8){cache=data.get(pos,1)*256+data.get(pos+1,1);bits=16;pos+=2;}
            for(unsigned i=0;i<n;++i){
                auto len=(codes[i/2]>>(4*(i%2)))&15u;
                if(bits<len){cache|=data.word(pos)<<bits;pos+=2;bits+=16;}
                int diff=int(cache&((1u<<len)-1));
                if(len&&diff<(1<<(len-1)))diff-=(1<<len)-1;
                cache>>=len;bits-=len;
                int value=pred[i%2]+=diff;
                require(unsigned(value)<4096);
                out[i]=std::uint16_t(value);
            }
        }
    });
}

// A Pixel Shift PEF stores the first exposure in IFD0 and the next
// three in raw SubIFDs. Only the viewer combines them. Keep the sensor
// probe on the measured, unmodified IFD0 mosaic and the shell on its JPEG.
bool Layout::shift_pef(Bytes b){
    if(p.packing!=65535||s.depth!=14||s.channels!=1||!s.bayer||
       (info.model!="PENTAX K-1"&&info.model!="PENTAX K-1 Mark II"&&info.model!="PENTAX K-3 Mark III")||
       std::uint64_t(s.width)*s.height>40ull*1024*1024)return false;
    Data file=tiff(b);
    unsigned count=0;
    Ifd root(file,file.get(4),count);
    auto subs=root.field(330);
    if(subs.count()!=3||root.num(262)!=32803||root.num(259)!=65535)return false;
    std::array<Payload,4> payloads;
    payloads[0]=p;
    auto end=std::size_t(p.stream.data()-b.data())+p.stream.size();
    for(unsigned i=1;i<4;++i){
        Ifd d(file,subs.at(i-1),count);
        require(d.str(272)==info.model&&d.num(256)==s.width&&d.num(257)==s.height&&
                d.num(258)==14&&d.num(259)==65535&&d.num(262)==32803&&d.num(277)==1&&
                d.num(278)==s.height&&d.num(273)>=end&&d.num(279));
        Layout shot;
        shot.info.format=info.format;
        shot.maker_note(d,d);
        payloads[i]=shot.p;
        payloads[i].stream=part(b,d.num(273),d.num(279));
        end=std::size_t(d.num(273))+d.num(279);
    }
    std::array<std::vector<std::uint16_t>,4> frames;
    rows(4,s.width*s.height,[&](unsigned first,unsigned last){
        for(unsigned i=first;i<last;++i){
            Sensor shot;
            shot.depth=s.depth;shot.width=s.width;shot.height=s.height;
            shot.samples.resize(shot.width*shot.height);
            pentax(shot,payloads[i]);
            frames[i]=std::move(shot.samples);
        }
    });
    combine_pentax(s,frames);
    return true;
}

void Layout::unpack(){
    if(info.format=="SRF")return srf_samples(s,p.stream);
    const auto format=info.format;
    const auto n=std::size_t(s.width)*s.height;
    const auto data=p.stream;
    if(format=="DCR"&&p.packing==7){
        s.samples=lossless_jpeg(data,s.width,s.height,12,false,2,false,0,false,false,true);
        for(auto& value:s.samples)value=s.linear[value];
        s.linear.clear();
        return;
    }
    s.samples.resize(n*s.channels);
    if(!strips.empty()){
        require(s.channels==1);
        auto dst=s.samples.data();
        for(auto strip:strips){
            if(s.depth==12){
                const unsigned bytes=format=="ERF"?16:3;
                for(size_t j=0;j<strip.size();j+=bytes)
                    for(unsigned k=0;k+2<bytes;k+=3){
                        const auto q=strip.data()+j+k;
                        *dst++=std::uint16_t(q[0]*16+(q[1]>>4));
                        *dst++=std::uint16_t((q[1]&15)*256+q[2]);
                    }
            }else{
                if(p.le)std::memcpy(dst,strip.data(),strip.size());
                else for(size_t j=0;j<strip.size();j+=2)dst[j/2]=std::uint16_t(strip[j]*256+strip[j+1]);
                dst+=strip.size()/2;
            }
        }
        require(dst==s.samples.data()+n);
        return;
    }
    if(flat){
        rows(s.height,s.width,[&](unsigned first,unsigned last){
            for(unsigned y=first;y<last;++y){
                if(flat->yuv()){
                    auto dst=s.samples.data()+3*y*s.width;
                    for(unsigned x=0;x<s.width;++x){
                        auto v=flat->rgb(data,x,y,s.linear);
                        std::copy(v.begin(),v.end(),dst+3*x);
                    }
                    continue;
                }
                auto row=data.data()+y*flat->stride();
                auto dst=s.samples.data()+y*s.width;
                for(unsigned x=0;x<s.width;++x)dst[x]=flat_sample(row,x);
            }
        });
        s.linear.clear();
        return;
    }
    if(format=="NEF"&&s.channels==3){
        if(p.packing==1){
            Data strip{data,p.le};
            for(unsigned i=0;i<s.samples.size();++i)
                s.samples[i]=uint16_t(s.depth==8?257*data[i]:strip.word(2*i));
            return;
        }
        // Small NEF on D810 and D4S: two 12-bit luma samples followed by two
        // signed-offset chroma codes. Interpolate only within a row.
        // Nominal inverse response at 64-code intervals, measured against
        // a linear D810 reference. Tonality above the measured range is approximate.
        static const auto response=[]{
            constexpr int knots[]{0,7,70,178,320,488,676,879,1095,1321,1558,1806,2070,2351,
                2656,2989,3355,3758,4204,4699,5250,5868,6561,7341,8224,9228,10374,11688,13202,14954,16383};
            std::array<uint16_t,4096> lut{};
            for(unsigned i=0;i<lut.size();++i){
                unsigned j=i>>6,f=i&63;
                lut[i]=j+1<std::size(knots)?uint16_t((knots[j]*(64-f)+knots[j+1]*f+32)>>6):16383;
            }
            return lut;
        }();
        rows(s.height,s.width,[&](unsigned first,unsigned last){
            for(unsigned y=first;y<last;++y){
                auto q=data.data()+3*y*s.width;
                auto dst=s.samples.data()+3*y*s.width;
                auto cb=[](auto t){return int(t[3])+((t[4]&15)<<8)-2048;};
                auto cr=[](auto t){return (t[4]>>4)+(t[5]<<4)-2048;};
                for(unsigned x=0;x<s.width;x+=2,q+=6){
                    auto next=x+2==s.width?q:q+6;
                    for(unsigned i=0;i<2;++i){
                        int l=i?(q[1]>>4)+(q[2]<<4):q[0]+((q[1]&15)<<8);
                        int u=cb(q)+(i?cb(next):cb(q)),v=cr(q)+(i?cr(next):cr(q));
                        auto code=[&](int bias){return response[std::clamp(l+((bias+16384)>>15),0,4095)];};
                        *dst++=code(38121*v);*dst++=code(-9356*u-19417*v);*dst++=code(48183*u);
                    }
                }
            }
        });
        return;
    }
    if(format=="MDC"){
        // Two offset green sensors and one alternating blue/red sensor.
        // Rows are grouped into six banks of 82 exposures. The final pair
        // is in a separate trailer. Green is native, chroma half-rate.
        for(unsigned i=0;i<493;++i){
            unsigned bank=(i%6)*82,row=i/6;
            auto line=[&](unsigned index){return data.data()+768*index;};
            auto a=line(i==492?1476:984+bank+row);
            auto b=line(i==492?1480:2*bank+row);
            auto c=line(i==492?1478:2*bank+82+row);
            auto even=s.samples.data()+2*i*s.width,odd=even+s.width;
            for(unsigned j=0;j<767;++j){
                even[2*j]=uint16_t(2*a[j+1]);
                odd[2*j+1]=uint16_t(2*b[j+1]);
                odd[2*j]=uint16_t(c[(j&~1u)+1]+c[(j+1)|1]);
                even[2*j+1]=uint16_t(c[std::max(2u,(j+1)&~1u)]+c[std::min(766u,(j&~1u)+2)]);
            }
        }
        return;
    }
    if(format=="CR3")return crx(s,p);
    if(format=="RW2"||format=="RWL")return panasonic(s,p);
    if((format=="3FR"||format=="FFF")&&p.packing==7)return hasselblad(s,p);
    if(format=="IIQ")return unpack_phase();
    if(format=="DCS"){
        for(std::size_t i=0;i<n;++i)s.samples[i]=s.linear[data[i]];
        s.linear.clear();
        return;
    }
    if(format=="DCR"){
        unpack_kodak();
        if(!s.linear.empty()){
            for(auto& v:s.samples){require(v<s.linear.size());v=s.linear[v];}
            s.linear.clear();
        }
        return;
    }
    if(format=="MOS"&&p.packing==99){
        auto decoded=lossless_jpeg(data,s.width,s.height,16,false,0,false,0,true);
        if(s.width==10320&&s.height==7752){
            // AFi-II 12 records alternating lines from opposite edges.
            for(unsigned i=0;i<s.height;++i){
                unsigned y=i%2?s.height-1-i/2:i/2;
                std::copy_n(decoded.data()+i*s.width,s.width,s.samples.data()+y*s.width);
            }
        }else s.samples=std::move(decoded);
        return;
    }
    if(format=="RAW"){
        if(info.model=="Kodak C603"){
            require(data.size()==n&&s.linear.size()==256);
            for(std::size_t i=0;i<n;++i)s.samples[i]=s.linear[data[i]];
            s.linear.clear();
            return;
        }
        require(s.depth==12||s.depth==14);
        if(data.size()>=2*n&&data.size()-2*n<=512){
            for(std::size_t i=0;i<n;++i)s.samples[i]=std::uint16_t((data[2*i]|(data[2*i+1]<<8))>>4);
            return;
        }
        if(p.version==3||info.model=="DMC-L10"){
            p.header=info.model=="DMC-L10"?1:0;
            p.version=4;
            return panasonic(s,p);
        }
        const auto pitch=(s.width*8u+4)/5;
        require(s.width%2==0&&data.size()==std::size_t(pitch)*s.height);
        rows(s.height,s.width,[&](unsigned first,unsigned last){
            for(unsigned y=first;y<last;++y){
                auto q=data.data()+y*pitch;
                auto out=s.samples.data()+y*s.width;
                for(unsigned x=0;x<s.width;x+=2){
                    auto k=x/10*16+x%10/2*3;
                    out[x]=std::uint16_t(q[k]|((q[k+1]&15)<<8));
                    out[x+1]=std::uint16_t((q[k+1]>>4)|(q[k+2]<<4));
                }
            }
        });
        return;
    }
    if(format=="CRW"&&info.model=="Canon PowerShot Pro70"){
        // Packed 10-bit MSB-first codes in little-endian words.
        for(unsigned j=0;j<n;j+=8){
            std::uint32_t bits=0;
            for(unsigned k=0,kb=0,left=0;k<8;++k){
                while(left<10){bits=(bits<<8)|data[j/8*10+(kb++^1u)];left+=8;}
                left-=10;
                s.samples[j+k]=uint16_t((bits>>left)&1023);
            }
        }
        return;
    }
    if(format=="CRW")return canon_crw(s,p);
    if(format=="MRW"&&info.model=="DiMAGE Z2"){
        for(unsigned y=0;y<s.height;++y){
            auto field=data.data()+(y&1)*z2_stride;
            for(unsigned x=0;x<s.width;x+=2){
                unsigned offset=((y/2)*s.width+x)*3/2;
                auto a=field[offset^3],b=field[(offset+1)^3],c=field[(offset+2)^3];
                s.samples[y*s.width+x]=a*16+(b>>4);
                s.samples[y*s.width+x+1]=(b&15)*256+c;
            }
        }
        return;
    }
    if(format=="ERF"||(format=="NEF"&&p.packing==32769&&info.model=="NIKON D100")){
        require(s.depth==12&&p.packing==32769&&s.width%10==0&&data.size()==n/10*16);
        for(std::size_t i=0;i<n;i+=2){
            auto q=data.data()+i/10*16+i%10*3/2;
            s.samples[i]=q[0]*16+(q[1]>>4);
            s.samples[i+1]=(q[1]&15)*256+q[2];
        }
        return;
    }
    if(format=="ARW"&&p.packing==32766)return sony_wavelet(s,data);
    if(format=="ARW"&&p.packing==32767){
        if(s.depth==12&&data.size()*2==3*n&&s.width%2==0){
            // Earlier ARW2 bodies can use packed, little-endian 12-bit pairs.
            for(std::size_t i=0;i<n;i+=2){
                auto q=data.data()+i/2*3;
                s.samples[i]=q[0]+((q[1]&15)<<8);
                s.samples[i+1]=q[2]*16+(q[1]>>4);
            }
            return;
        }
        sony(s,p);
        // The A350 records four padding rows after the active array.
        if(info.model=="DSLR-A350")std::fill(s.samples.begin()+s.bottom*s.width,s.samples.end(),0);
        return;
    }
    if(format=="ARW"&&p.packing==7){
        unsigned across=s.width/512;
        auto base=tile_base;
        rows(tile_offsets.count(),512*512,[&](unsigned begin,unsigned end){
            for(unsigned i=begin;i<end;++i){
                unsigned at=tile_offsets.at(i);
                require(at>=base);
                auto tile=part(data,at-base,tile_sizes.at(i));
                while(!tile.empty()&&tile.back()==255)tile=tile.first(tile.size()-1);
                if(s.channels==4){
                    auto values=lossless_jpeg(tile,1024,512,16,false,3,true);
                    auto dest=s.samples.data()+4*((i/across)*512*s.width+(i%across)*512);
                    auto clip=[](double v){return static_cast<std::uint16_t>(std::clamp(v,0.,65535.));};
                    for(unsigned y=0;y<512;++y)for(unsigned x=0;x<512;x+=2){
                        auto a=values.data()+1024*y+2*x;
                        int u=a[2]-16383,v=a[3]-16383;
                        for(unsigned k=0;k<2;++k){
                            auto out=dest+4*(y*s.width+x+k);
                            out[0]=clip(a[k]+1.402*v);
                            out[1]=clip(a[k]-.34414f*static_cast<float>(u)-.71414f*static_cast<float>(v));
                            out[2]=clip(a[k]+1.772*u);
                        }
                    }
                    continue;
                }
                auto values=lossless_jpeg(tile,1024,256,14,false,4);
                auto dest=s.samples.data()+(i/across)*512*s.width+(i%across)*512;
                for(unsigned y=0;y<256;++y)for(unsigned x=0;x<256;++x){
                    auto a=values.data()+1024*y+4*x;
                    auto out=dest+2*y*s.width+2*x;
                    out[0]=a[0];out[1]=a[1];out[s.width]=a[2];out[s.width+1]=a[3];
                }
            }
        });
        return;
    }
    if(format=="PEF"&&p.packing==65535)return pentax(s,p);
    if(format=="NEF"&&p.packing==34713){
        if(data.size()>=4&&Data{data}.get(0)==0xff10ff50)return nikon_he(s,data);
        if(!p.meta.b.empty()){
            p.version=(info.model=="NIKON 1 J1"||info.model=="NIKON 1 V1")?1:0;
            return nikon(s,p);
        }
        // Some Nikon bodies use Compression=34713 without predictor
        // data for ordinary packed pairs. Accept only an exact payload
        // with either tight rows or 16-byte row alignment.
        const unsigned packed=s.width/2*3;
        const unsigned stride=data.size()==std::size_t(packed)*s.height?packed:(packed+15)&~15u;
        if(s.depth==12&&p.le&&s.width%2==0&&data.size()==std::size_t(stride)*s.height){
            rows(s.height,s.width,[&](unsigned begin,unsigned end){
                for(unsigned y=begin;y<end;++y){
                    auto q=data.data()+std::size_t(y)*stride;
                    auto dst=s.samples.data()+y*s.width;
                    for(unsigned x=0;x<s.width;x+=2,q+=3){
                        dst[x]=std::uint16_t(q[0]|((q[1]&15)<<8));
                        dst[x+1]=std::uint16_t((q[1]>>4)|(q[2]<<4));
                    }
                }
            });
            return;
        }
        const unsigned pitch=((s.width*14+127)/128)*16;
        if(s.depth!=14||!p.le||s.width%4||data.size()!=std::size_t(pitch)*s.height)unsupported();
        rows(s.height,s.width,[&](unsigned begin,unsigned end){
            for(unsigned y=begin;y<end;++y){
                auto q=data.data()+y*pitch;
                for(unsigned x=0;x<s.width;x+=4,q+=7){
                    auto out=s.samples.data()+y*s.width+x;
                    out[0]=q[0]+((q[1]&63)<<8);
                    out[1]=(q[1]>>6)+(q[2]<<2)+((q[3]&15)<<10);
                    out[2]=(q[3]>>4)+(q[4]<<4)+((q[5]&3)<<12);
                    out[3]=(q[5]>>2)+(q[6]<<6);
                }
            }
        });
        return;
    }
    if(format=="RAF"&&(s.depth==14||s.depth==16)&&!p.packing&&data.size()>=16&&Data{data}.word(0)==0x4953)
        return compressed_raf(s,data);
    if(format=="RAF"&&info.model=="FinePix F700"){
        require(data.size()==4*n);
        for(unsigned y=0;y<s.height;++y)
            std::memcpy(s.samples.data()+y*s.width,data.data()+4*y*s.width,2*s.width);
        return;
    }
    if(format=="RAF"&&info.model=="DBP for GX680"){
        require(data.size()==2*n&&s.width%8==0);
        const unsigned width=s.width/8;
        for(unsigned stripe=0;stripe<8;++stripe)for(unsigned y=0;y<s.height;++y){
            auto src=data.data()+2*(stripe*s.height+y)*width;
            auto dst=s.samples.data()+y*s.width+stripe*width;
            for(unsigned x=0;x<width;++x)dst[x]=std::uint16_t(256*src[2*x]+src[2*x+1]);
        }
        return;
    }
    if(format=="RAF"&&p.packing==4&&p.version==1&&s.depth==14&&
       s.width%16==0&&data.size()==n/4*7){
        // 16 samples in seven little-endian words, most significant bits first.
        rows(s.height,s.width,[&](unsigned first,unsigned last){
            for(unsigned i=first*s.width;i<last*s.width;i+=16){
                auto q=data.data()+i/4*7;
                std::uint64_t bits=0;
                unsigned left=0;
                for(unsigned j=0;j<16;++j){
                    if(left<14){
                        bits=(bits<<32)|unsigned(q[0])|(unsigned(q[1])<<8)|
                             (unsigned(q[2])<<16)|(unsigned(q[3])<<24);
                        q+=4;left+=32;
                    }
                    left-=14;
                    s.samples[i+j]=static_cast<std::uint16_t>((bits>>left)&16383);
                }
            }
        });
        return;
    }
    if(format=="ORF"&&s.depth==16&&data.size()<n*3/2)return olympus(s,p);
    if(format=="SRW"&&(!p.meta.b.empty()||p.packing>=32772))return samsung(s,p);
    if(format!="RAF"&&format!="SRW"&&format!="NRW"&&p.packing!=1&&p.packing!=32773)unsupported();
    if(data.size()==2*n){
        bool le=format=="SRW"||p.le;
        unsigned shift=0;
        if(format=="NRW"&&p.packing==34713){le=false;shift=s.white[0]==4095?4:0;}
        if(format=="ORF")shift=s.white[0]==1023?6:s.white[0]==16383?2:4;
        if(info.model=="EX2F")shift=1;
        if(le&&!shift){std::memcpy(s.samples.data(),data.data(),data.size());return;}
        for(std::size_t i=0;i<n;++i){
            auto bytes=data.data()+2*i;
            s.samples[i]=static_cast<std::uint16_t>(((bytes[le?1:0]<<8)|bytes[le?0:1])>>shift);
        }
        return;
    }
    if(format=="ORF"&&s.depth==16&&s.width%10==0&&n/10*16==data.size()){
        for(unsigned i=0;i<n;i+=2){
            auto q=data.data()+i/10*16+(i%10)*3/2;
            s.samples[i]=q[0]+((q[1]&15)<<8);
            s.samples[i+1]=q[2]*16+(q[1]>>4);
        }
        return;
    }
    if(format=="ORF"&&s.depth==12&&p.header){
        require(s.height%2==0&&s.width%2==0&&data.size()==n*3/2+p.header);
        for(unsigned y=0;y<s.height;++y){
            unsigned start=(y&1?unsigned(n*3/4)+p.header:0)+(y/2)*s.width*3/2;
            for(unsigned i=0;i<s.width;i+=2){
                auto q=data.data()+start+i*3/2;
                s.samples[y*s.width+i]=q[0]*16+(q[1]>>4);
                s.samples[y*s.width+i+1]=(q[1]&15)*256+q[2];
            }
        }
        return;
    }
    if(s.depth!=12||(data.size()*2<3*n||data.size()*2>3*n+(format=="NRW"||format=="RAF"?8192u:0u))||s.width%2)unsupported();
    const bool little=(format=="RAF"&&!p.version)||(format=="SRW"&&s.width!=4704);
    const unsigned swap=((format=="NRW"&&p.packing==1)||format=="ORF"||(format=="RAF"&&p.version))?3:0;
    bool fields=format=="NEF"&&info.model.starts_with("E");
    require(!fields||s.height%2==0);
    require(!swap||data.size()%4==0);
    rows(s.height,s.width,[&](unsigned begin,unsigned end){
        for(unsigned i=begin*s.width;i<end*s.width;i+=2){
            unsigned source=i;
            if(fields)source=((i/s.width)/2+(i/s.width%2)*(s.height/2))*s.width+i%s.width;
            unsigned pos=source/2*3;
            unsigned a=data[pos^swap],b=data[(pos+1)^swap],c=data[(pos+2)^swap];
            s.samples[i]=static_cast<std::uint16_t>(little?a+((b&15)<<8):a*16+(b>>4));
            s.samples[i+1]=static_cast<std::uint16_t>(little?c*16+(b>>4):((b&15)<<8)+c);
        }
    });
}
}
}
namespace cpv {
std::string_view camera_signature(std::span<const std::uint8_t> b)noexcept{
    try{return raw::camera::identify(b);}catch(...){return {};}
}
Image sinar_thumbnail(TiffInput source,unsigned root,unsigned edge,CameraInfo& info){
    // The directory and its strings are after the image data. Keep
    // offsets file-relative while borrowing just this metadata window.
    raw::camera::require(root>=65536&&root<source.length);
    const auto start=root-65536;
    std::vector<std::uint8_t> index(std::min<std::uint64_t>(131072,source.length-start));
    source.read(source.context,start,index);
    Image thumbnail;
    raw::Sensor sensor;
    info=raw::camera::capture(index,"STI",&sensor,&source,start,root,edge,&thumbnail);
    info.model={};
    if(!thumbnail.pixels.empty())return thumbnail;
    info.rgb_orientation=1;
    return raw::render_bayer_thumbnail(sensor,edge);
}
// Pixel Shift ARQ stores four 14-bit readings per location in RGGB
// order. Inspect the raw directory before permitting the large stream.
namespace {
struct Arq {
    unsigned offset{},width{},height{},orientation{},x{},y{},w{},h{},white{};
    std::array<unsigned,4> black{};
    raw::Triple neutral{};
    const raw::camera::Profile* profile{};
    unsigned rows{};
    std::vector<unsigned> offsets;
};
Arq arq_index(std::span<const std::uint8_t> header,std::uint64_t length){
    using namespace raw::camera;
    auto f=tiff(header);
    require(f.le&&f.word(2)==42&&f.get(4)==8);
    unsigned count=0;
    Ifd root(f,8,count);
    const auto model=root.str(272);
    require(root.str(271)=="SONY"&&root.num(254)==1&&root.field(330).count()==1&&
            pixel_shift_body(model));
    Ifd dir(f,root.num(330),count);
    Arq a{};
    a.orientation=root.num(274,1);
    a.width=dir.num(256);a.height=dir.num(257);
    for(const auto& p:profiles)if(p.format=="ARW"&&p.model==model&&p.phase=="0112"&&
            p.width==a.width&&p.height==a.height&&
            ((p.width==8000&&p.height==5320)||(p.width==9600&&p.height==6376)||
             (p.width==8672&&p.height==5784)))a.profile=&p;
    require(a.profile&&a.orientation>=1&&a.orientation<=8&&
            !dir.num(254)&&dir.num(262)==32892&&dir.num(259)==1&&
            dir.num(277)==4&&dir.num(284)==1&&
            !dir.field(324)&&!dir.field(325)&&dir.num(317,1)==1&&dir.num(266,1)==1);
    const auto depth=dir.field(258),offsets=dir.field(273),sizes=dir.field(279);
    require(depth.count()==1||depth.count()==4);
    for(unsigned i=0;i<depth.count();++i)require(depth.at(i)==14);
    a.rows=std::min(a.height,dir.num(278,a.height));
    require(a.rows&&offsets.count()==(a.height+a.rows-1)/a.rows&&sizes.count()==offsets.count());
    std::vector<std::pair<unsigned,unsigned>> ranges;
    for(unsigned i=0;i<offsets.count();++i){
        const auto at=offsets.at(i),bytes=8*a.width*std::min(a.rows,a.height-i*a.rows);
        require(at>=header.size()&&sizes.at(i)==bytes&&at<=length&&bytes<=length-at);
        a.offsets.push_back(at);
        ranges.emplace_back(at,at+bytes);
    }
    std::sort(ranges.begin(),ranges.end());
    a.offset=ranges.front().first;
    for(unsigned i=1;i<ranges.size();++i)require(ranges[i-1].second<=ranges[i].first);
    require(ranges.back().second==length);
    auto origin=dir.field(50719),extent=dir.field(50720);
    require(origin.count()==2&&extent.count()==2);
    a.x=origin.at();a.y=origin.at(1);a.w=extent.at();a.h=extent.at(1);
    require(a.w&&a.h&&a.w<=a.width&&a.h<=a.height&&a.x<=a.width-a.w&&a.y<=a.height-a.h);
    auto levels=dir.field(0x7310),balance=dir.field(0x7313);
    require(levels.count()==4&&levels.type==3&&balance.count()==4&&balance.type==8);
    a.white=dir.num(50717);
    require(a.white==16383||a.white==a.profile->white);
    for(unsigned k=0;k<4;++k){
        a.black[k]=levels.at(k);
        require(a.black[k]<a.white&&balance.at(k)>0&&balance.at(k)<32768);
    }
    const double green=.5*(balance.at(1)+balance.at(2));
    a.neutral={green/balance.at(0),1.,green/balance.at(3)};
    for(double c:a.neutral)require(c>=.05&&c<=8.);
    return a;
}
}
raw::Sensor unpack_sony_arq(TiffInput in){
    using namespace raw::camera;
    constexpr unsigned prefix=256u<<10;
    require(in.length>=prefix&&in.length<=sony_arq_limit);
    auto read=[&](std::uint64_t offset,std::span<std::uint8_t> dest){
        if(in.read)in.read(in.context,offset,dest);
        else{
            require(offset<=in.memory.size()&&dest.size()<=in.memory.size()-offset);
            std::memcpy(dest.data(),in.memory.data()+offset,dest.size());
        }
    };
    std::vector<std::uint8_t> buf(prefix);
    read(0,buf);
    const auto a=arq_index(buf,in.length);
    raw::Sensor s;
    s.width=a.width;s.height=a.height;s.depth=14;s.channels=3;s.orientation=a.orientation;
    s.x=a.x;s.y=a.y;s.w=a.w;s.h=a.h;s.right=a.width;s.bottom=a.height;
    // Keep the full green sum until normalization. Rounding to a single
    // ADC reading here would discard half-code values.
    s.black={double(a.black[0]),double(a.black[1]+a.black[2]),double(a.black[3])};
    s.white={double(a.white),2.*a.white,double(a.white)};
    s.camera.neutral=a.neutral;
    s.camera.matrix=true;
    for(unsigned k=0;k<9;++k)s.camera.color[0][k]=a.profile->xyz[k]*.0001;
    s.samples.resize(3ull*a.width*a.height);
    constexpr unsigned batch=32;
    const auto stride=8*a.width;
    if(in.read)buf.resize(batch*stride);
    for(unsigned y=0;y<a.height;){
        const auto local=y%a.rows;
        auto n=std::min({batch,a.height-y,a.rows-local});
        const auto offset=a.offsets[y/a.rows]+std::uint64_t(local)*stride;
        const std::uint8_t* p;
        if(in.read){
            read(offset,std::span(buf).first(stride*n));
            p=buf.data();
        }else p=part(in.memory,offset,stride*n).data();
        auto dst=s.samples.data()+3ull*y*a.width;
        y+=n;
        // Validate all four 14-bit lanes together after the loop. Preserve
        // the 15-bit green sum and permit vectorized interleaved loads.
        unsigned high=0;
        for(unsigned i=0;i<n*a.width;++i,p+=8,dst+=3){
            auto word=[&](unsigned x){return unsigned(p[x])+(unsigned(p[x+1])<<8);};
            unsigned r=word(0),g=word(2),g2=word(4),b=word(6);
            high|=r|g|g2|b;
            dst[0]=std::uint16_t(r);dst[1]=std::uint16_t(g+g2);dst[2]=std::uint16_t(b);
        }
        require(high<=16383);
    }
    return s;
}
Image decode_sony_arq(TiffInput in){return raw::render(unpack_sony_arq(in));}

CameraPreviewRange camera_preview_range(std::span<const std::uint8_t> header,std::uint64_t length,unsigned edge){
    using namespace raw::camera;
    CameraPreviewRange result;
    result.format=has_cr2_signature(header)?"CR2":has_dng_signature(header)?"DNG":identify(header);
    auto format=result.format;
    if(format.empty())return {};
    if(format=="ARQ"){
        auto a=arq_index(header.first(std::min<std::size_t>(header.size(),256u<<10)),length);
        auto f=tiff(header);
        unsigned count=0;
        Ifd root(f,8,count);
        result.offset=root.num(513);result.size=root.num(514);
        require(result.offset>=8&&result.offset<a.offset&&result.size<=a.offset-result.offset&&result.size<=16u<<20);
        result.orientation=a.orientation;
        return result;
    }
    auto offer=[&](unsigned offset,unsigned size){
        if(offset&&size>result.size&&size<=16u*1024*1024&&std::uint64_t(offset)+size<=length){
            result.offset=offset;result.size=size;
        }
    };
    unsigned count=0;
    if(format=="RAF"){
        Data f{header};
        offer(f.get(84),f.get(88));
        auto pos=std::size_t(f.get(84));
        auto jpeg=part(header,pos,std::min<std::size_t>(header.size()-std::min(pos,header.size()),result.size));
        require(text(part(jpeg,6,4))=="Exif");
        auto ex=tiff(jpeg.subspan(12));
        result.orientation=Ifd(ex,ex.get(4),count).num(274,1);
        if(trimmed(part(header,28,32))=="FinePixS2Pro")result.orientation=1;
    }else if(format=="CR3"){
        // Index only complete moov boxes. Track offsets refer to the logical
        // file, not to the bounded header supplied here.
        Boxes top{header,count,{},{}};
        while(top.next()&&top.type!="moov"){}
        require(top.type=="moov");
        Boxes box{top.body,count,{},{}};
        bool oriented=false;
        while(box.next()){
            if(box.type=="uuid"&&box.body.size()>=16&&Data{box.body}.get(0)==0x85c0b687){
                auto ex=tiff(box.child("CMT1",16));
                result.orientation=Ifd(ex,ex.get(4),count).num(274,1);
                oriented=true;
            }else if(box.type=="trak"){
                auto table=box;
                for(Text name:{"mdia","minf","stbl"})table.body=table.child(name);
                const auto [start,n]=canon_sample(table);
                if(!n)continue;
                table.body=table.child("stsd");
                table.body=table.child("CRAW",8);
                if(table.body.size()>=82&&!table.child("JPEG",82).empty())
                    offer(start,n);
            }
        }
        if(!oriented)return {};
    }else{
        auto f=tiff(header);
        Ifd root(f,f.get(4),count);
        result.orientation=root.num(274,1);
        if(format=="MOS"){
            auto packets=root.field(34310,true).b;
            for(unsigned i=0;i<128&&packets.size()>=52&&text(packets.first(4))=="PKTS";++i){
                auto n=Data{packets}.get(48);
                if(trimmed(packets.subspan(8,40))=="JPEG_preview_data"){
                    auto offset=unsigned(packets.data()-header.data())+52;
                    if(std::uint64_t(offset)+n<=root.num(324))offer(offset,n);
                    break;
                }
                if(n>packets.size()-52)break;
                packets=packets.subspan(52+n);
            }
        }else if(format=="DNG"){
            // A single-strip JPEG only. Never pass a sensor SOF3 tile or
            // a single crop tile to the ordinary JPEG decoder.
            // An fp L can also store a 37+ MiB full-size JPEG. Keep
            // the normal choice for small icons. Only use the larger
            // extent when the bounded preview cannot supply enough pixels.
            unsigned standardEdge=0,wideOffset=0,wideSize=0;
            auto photo=[&](const Ifd& dir){
                auto color=dir.num(262);
                if((color==6||color==2)&&dir.num(259)==7&&dir.field(273).count()==1&&
                   dir.num(278,dir.num(257))>=dir.num(257)){
                    unsigned off=dir.num(273),size=dir.num(279);
                    const unsigned w=dir.num(256),h=dir.num(257);
                    auto prior=result.size;
                    offer(off,size);
                    if(result.size>prior)standardEdge=std::max(w,h);
                    if(size>16u*1024*1024&&size<=40u*1024*1024&&off>=8&&
                       std::uint64_t(off)+size<=length&&w&&h&&std::max(w,h)>=edge&&
                       std::uint64_t(w)*h<=64ull*1024*1024&&(!wideSize||size<wideSize)){
                        wideOffset=off;wideSize=size;
                    }
                }
            };
            photo(root);
            auto subs=root.field(330);
            require(subs.count()<=31);
            for(unsigned i=0;i<subs.count();++i)if(subs.at(i)<header.size())photo(Ifd(f,subs.at(i),count));
            if(wideSize&&standardEdge<edge){
                result.offset=wideOffset;
                result.size=wideSize;
            }
        }else if(format=="CR2"){
            if(root.num(259)==6)offer(root.num(273),root.num(279));
        }else if(format=="RW2"||format=="RWL"||format=="RAW"){
            // JpgFromRaw is a TIFF byte field whose value is outside the directory.
            for(std::size_t i=0;i<root.items.b.size();i+=12){
                if(root.items.word(i)!=46)continue;
                auto type=root.items.word(i+2);
                if((type==7||type==1)&&root.items.get(i+4)>4)
                    offer(root.items.get(i+8),root.items.get(i+4));
            }
        }else if(format=="ORF"){
            Ifd exif(f,root.num(34665),count);
            auto note=exif.field(37500,true).b;
            auto head=text(part(note,0,16));
            require(head.starts_with("OM SYSTEM")||head.starts_with("OLYMPUS"));
            Data data{note,true};
            Ifd maker(data,head.starts_with("OM")?16:12,count);
            Ifd settings(data,maker.num(0x2020),count);
            auto pos=std::size_t(note.data()-header.data())+settings.num(257);
            if(pos<length)offer(unsigned(pos),settings.num(258));
        }else if(format=="FFF"||format=="3FR"){
            if(root.num(259)==7&&root.num(262)==6){
                offer(root.num(273),root.num(279));
                require(result.orientation>=1&&result.orientation<=8);
                return result;
            }
            auto depths=root.field(258);
            unsigned w=root.num(256),h=root.num(257);
            require(w&&h&&std::uint64_t(w)*h<=2u*1024*1024&&root.num(259)==1&&
                    root.num(262)==2&&root.num(277)==3&&root.num(284,1)==1&&
                    root.num(278,h)>=h&&depths.count()==3&&root.num(279)==3*w*h);
            for(unsigned c=0;c<3;++c)require(depths.at(c)==8);
            offer(root.num(273),root.num(279));
            result.rgb_width=w;result.rgb_height=h;
        }else if(format=="ARW"||format=="NEF"||format=="NRW"||format=="PEF"||
                 format=="SRW"||format=="SR2"||format=="KDC"){
            auto visit=[&](const Ifd& dir){offer(dir.num(513),dir.num(514));};
            visit(root);
            auto subs=root.field(330);
            require(subs.count()<=32);
            for(unsigned i=0;i<subs.count();++i){
                const auto pos=subs.at(i);
                if(pos<header.size())visit(Ifd(f,pos,count));
                else if(format=="NEF"&&pos<length&&length-pos>=6&&
                        (!result.pending_directory||pos<result.pending_directory))
                    result.pending_directory=pos;
            }
            for(unsigned pos=format=="PEF"?root.next:0,k=0;pos&&pos<header.size()&&k<3;++k){
                Ifd dir(f,pos,count);visit(dir);pos=dir.next;
            }
            if((format=="NEF"||format=="NRW")&&length<=64u*1024*1024){
                Layout layout;
                layout.info.entries=count;
                layout.info.format=format;
                layout.maker_note(root,{});
                result.small_preview=layout.info.small_preview;
            }
        }
    }
    require(result.orientation>=1&&result.orientation<=8);
    return result;
}
std::uint64_t camera_preview_end(std::span<const std::uint8_t> header,std::uint64_t limit){
    using namespace raw::camera;
    auto format=identify(header);
    if(format!="SRF"&&format!="NEF"&&format!="NRW"&&format!="ARW"&&format!="PEF")return 0;
    auto file=tiff(header);
    unsigned count=0;
    Ifd root(file,file.get(4),count);
    std::uint64_t end=0;
    auto candidate=[&](const Ifd& dir){
        auto offset=dir.num(513),size=dir.num(514);
        const auto extent=std::uint64_t(offset)+size;
        if(offset&&size>=4&&extent<=limit)end=std::max(end,extent);
    };
    candidate(root);
    auto subs=root.field(330);
    if(subs.count()>32)return 0;
    for(unsigned i=0;i<subs.count();++i)
        if(subs.at(i)<header.size())candidate(Ifd(file,subs.at(i),count));
    for(unsigned pos=root.next,i=0;pos&&i<3;++i){
        Ifd dir(file,pos,count);
        candidate(dir);
        pos=dir.next;
    }
    return end;
}
CameraInfo embedded_camera_info(std::span<const std::uint8_t> b){
    raw::camera::Layout layout;
    layout.embedded(b);
    return layout.info;
}
unsigned broadcom_preview_size(std::span<const std::uint8_t> header,std::uint64_t length,
                                std::span<const std::uint8_t> block)noexcept{
    try{
        if(auto m=raw::camera::module(header,length);m&&(block.empty()||raw::camera::module_header(*m,block)))
            return static_cast<unsigned>(length-m->size());
    }catch(...){}
    return 0;
}
CameraInfo camera_info(std::span<const std::uint8_t> b){
    if(auto m=raw::camera::module(b,b.size()))return raw::camera::broadcom(*m,b,nullptr);
    const auto format=camera_signature(b);
    if(format=="K25")return raw::camera::DC25(b).info;
    if(format=="ARI"||format=="STI")return raw::camera::capture(b,format,nullptr);
    if(format=="X3F"){
        auto info=raw::camera::foveon(b,nullptr);
        info.sigma_preview=raw::camera::sigma_preview(info.preview);
        return info;
    }
    return raw::camera::Layout(b).info;
}
raw::Sensor raw::unpack_camera(std::span<const std::uint8_t> b){
    if(auto m=camera::module(b,b.size())){Sensor s;camera::broadcom(*m,b,&s);return s;}
    const auto format=camera_signature(b);
    if(format=="ARI"||format=="STI"){Sensor s;camera::capture(b,format,&s);return s;}
    if(format=="X3F"){Sensor s;camera::foveon(b,&s);return s;}
    camera::Layout layout(b);
    layout.unpack();
    return std::move(layout.s);
}
// Early PowerShots have complementary filters, not a Bayer mosaic.
// Each 2x2 cell contains green, magenta, cyan and yellow. The Pro70
// reverses the columns on alternate row pairs. Coefficients are the
// least-squares inverse of each normalized four-channel response.
static Image complementary(const raw::Sensor &s,bool half){
    const bool pro=s.width==1552;
    constexpr float pro70[12]{-.625999f,3.137639f,-4.237014f,2.725374f,
        .744936f,-.473743f,.085805f,.643002f,-.349292f,.772482f,1.50106f,-.924251f};
    constexpr float g1[12]{-1.672135f,2.298441f,-2.677288f,3.050982f,
        .59118f,-.441496f,.107078f,.743239f,.17377f,.844283f,1.170512f,-1.188564f};
    auto m=pro?pro70:g1;
    float white[4]{.73163f,.81072f,1.16698f,1.01958f};
    if(pro){white[0]=.7558f;white[1]=.86563f;white[2]=1.1858f;white[3]=1.02342f;}
    auto phase=[&](unsigned y,unsigned x){
        return (x&1)^((y&1)*3)^(pro?(3^((y>>1)&1)):0);
    };
    raw::Sensor output;
    output.right=output.w=output.width=s.w>>(half?1:0);
    output.bottom=output.h=output.height=s.h>>(half?1:0);
    output.channels=3;output.depth=16;output.orientation=s.orientation;
    output.black={0,0,0};output.white.fill(65535);
    output.samples.resize(3*output.w*output.h);
    raw::rows(output.h,output.w,[&](unsigned first,unsigned last){
        for(unsigned y=first;y<last;++y)for(unsigned x=0;x<output.w;++x){
            unsigned i=s.x+(half?2*x:x),j=s.y+(half?2*y:y);
            float v[4]{},weights[4]{};
            for(unsigned r=half?j:std::max(s.y,j?j-1:0);r<std::min(s.bottom,j+2);++r)
                for(unsigned t=half?i:std::max(s.x,i?i-1:0);t<std::min(s.right,i+2);++t){
                    unsigned ch=phase(r,t);
                    float weight=half?1.f:float((1+(r==j))*(1+(t==i)));
                    v[ch]+=weight*(float(s.samples[r*s.width+t])-float(s.black[0]));
                    weights[ch]+=weight;
                }
            for(unsigned k=0;k<4;++k)v[k]/=weights[k]*white[k]*float(1023-s.black[0]);
            auto out=output.samples.data()+3*(y*output.w+x);
            for(unsigned c=0;c<3;++c){
                float sample=0;
                for(unsigned k=0;k<4;++k)sample+=m[4*c+k]*v[k];
                out[c]=uint16_t(std::clamp(sample,0.f,1.f)*65535+.5f);
            }
        }
    });
    return raw::render(output);
}
Image decode_camera_preview(std::span<const std::uint8_t> b,unsigned edge){
    const auto format=camera_signature(b);
    if(format=="K25")return raw::camera::DC25(b).render();
    if(format=="ARI"||format=="STI")return raw::render_bayer_thumbnail(raw::unpack_camera(b),edge);
    raw::camera::Layout layout(b);
    const auto& d=layout.info;
    if(layout.flat)return layout.flat_preview(edge);
    if(d.format!="CR3"&&d.reduced_width&&d.reduced_height){
        auto& s=layout.s;
        layout.unpack();
        if(d.format=="IIQ")layout.correct_phase();
        if(d.format=="CRW"&&!s.bayer)return complementary(s,true);
        return raw::render_bayer_thumbnail(s,edge);
    }
    if(d.format!="CR3"||!d.reduced_width||!d.reduced_height||!layout.s.bayer||
       layout.s.pattern!=std::array<unsigned,4>{0,1,1,2}||
       d.reduced_width>=d.width||d.reduced_height>=d.height)raw::camera::unsupported();
    auto& s=layout.s;
    s.width=s.w=s.right=d.reduced_width;
    s.height=s.h=s.bottom=d.reduced_height;
    s.x=s.y=s.left=s.top=0;
    const bool half=layout.reduced.version==3&&edge<=s.width/4&&s.width%4==0&&s.height%4==0;
    s.samples.resize(std::size_t(s.width)*s.height/(half?4:1));
    raw::camera::crx(s,layout.reduced,half);
    if(half){s.width/=2;s.height/=2;}
    if(edge<=s.width/2&&s.orientation==1)return raw::render_rggb_thumbnail(s);
    if(half){s.w=s.right=s.width;s.h=s.bottom=s.height;}
    return raw::render(s);
}
// Only small baseline JPEGs and bounded RGB thumbnails can guide colour.
// Failure of optional metadata must not prevent sensor rendering.
static Image camera_guide(const CameraInfo &d) {
    if (!d.rgb_preview.empty() && d.rgb_width <= 640 && d.rgb_height <= 480) {
        Image img{d.rgb_width, d.rgb_height, {}};
        img.pixels.resize(4 * img.width * img.height);
        for (unsigned y = 0; y < img.height; ++y)
            for (unsigned x = 0; x < img.width; ++x) {
                auto p = d.rgb_preview.data() + y * d.rgb_stride + 3 * x;
                auto dst = img.pixels.data() + 4 * (y * img.width + x);
                dst[0] = p[2];
                dst[1] = p[1];
                dst[2] = p[0];
                dst[3] = 255;
            }
        return img;
    }
    auto jpeg = !d.sigma_preview.empty() ? d.sigma_preview : !d.small_preview.empty() ? d.small_preview : d.preview;
    if (jpeg.size() < 16 || jpeg.size() > 1024 * 1024 || jpeg[0] != 255 || jpeg[1] != 216)
        return {};
    for (size_t pos = 2; pos + 10 < jpeg.size();) {
        if (jpeg[pos++] != 255)
            break;
        unsigned mark = jpeg[pos++];
        auto word = [&](size_t p) { return 256u * jpeg[p] + jpeg[p + 1]; };
        unsigned length = word(pos);
        if (length < 2 || length > jpeg.size() - pos)
            break;
        if (mark == 192) {
            unsigned h = word(pos + 3), w = word(pos + 5);
            if (!h || !w || w > 2048 || h > 2048)
                break;
            try {
                return decode_jpeg_reduced(jpeg, std::max(w, h) > 1024 ? 8 : std::max(w, h) > 512 ? 4 : 2);
            } catch (const std::runtime_error &) {
                break;
            }
        }
        if (mark < 224 && mark != 219 && mark != 196 && mark != 221 && mark != 254)
            break;
        pos += length;
    }
    return {};
}
Image decode_camera(std::span<const std::uint8_t> b) {
    const auto format=camera_signature(b);
    if(format=="K25")return raw::camera::DC25(b).render();
    if(format=="PEF"||format=="IIQ"){
        raw::camera::Layout layout(b);
        if(format!="PEF"||!layout.shift_pef(b))layout.unpack();
        if(format=="IIQ")layout.correct_phase();
        return raw::render(layout.s);
    }
    auto s = raw::unpack_camera(b);
    if (!s.bayer && s.channels==1 && camera_signature(b)=="CRW")return complementary(s,false);
    if (s.stacked_rgb || s.emerald_gain != 1) {
        if(s.subsampled_rg)raw::camera::calibrate_quattro(s);
        auto guide = camera_guide(camera_info(b));
        return raw::render(s, &guide);
    }
    return raw::render(s);
}
}
