#include "dng.hpp"
#include "raw.hpp"
#include "raw_jpeg.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#include "tiff_lzw.hpp"
#include "tiff_packbits.hpp"
#include "tiff_predictor.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <stdexcept>

namespace cpv {
namespace {
using B=DngBytes;
using U=std::uint64_t;
constexpr U Mi=1024*1024;
void require(bool ok,const char* msg="Invalid or unsupported DNG"){if(!ok)throw std::runtime_error(msg);}
struct Reader {
    B data;
    bool le;
    B slice(U p,U n)const{
        require(p<=data.size()&&n<=data.size()-p,"DNG range");
        return data.subspan(p,n);
    }
    unsigned get(U p,unsigned n=4)const{
        auto b=slice(p,n);unsigned x=0;
        for(unsigned k=0;k<n;++k)x=(x<<8)|b[le?n-1-k:k];
        return x;
    }
};
struct Field {
    Reader r;
    unsigned type,n;
    unsigned number(unsigned index=0)const{
        require(index<n&&(type==1||type==3||type==4||type==13));
        unsigned size=type==1?1:type==3?2:4;
        return r.get(U(index)*size,size);
    }
    double real(unsigned i=0)const{
        require(i<n);
        if(type!=5&&type!=10)return number(i);
        auto value=[&](U p)->double{
            unsigned v=r.get(p);
            return type==10?double(std::bit_cast<std::int32_t>(v)):double(v);
        };
        double den=value(U(i)*8+4);require(den!=0);
        return value(U(i)*8)/den;
    }
};
struct Ifd {
    std::map<unsigned,Field> fields;
    unsigned next=0;
    bool has(unsigned tag)const{return fields.contains(tag);}
    const Field& field(unsigned tag,unsigned count=0)const{
        auto i=fields.find(tag);
        require(i!=fields.end()&&i->second.n&&(!count||i->second.n==count),"DNG tag size");
        return i->second;
    }
    unsigned one(unsigned tag,unsigned fallback=0)const{return has(tag)?field(tag,1).number():fallback;}
    template<class A> void read(unsigned tag,A& a)const{
        if(!has(tag))return;
        auto& f=field(tag,static_cast<unsigned>(a.size()));
        for(unsigned i=0;i<a.size();++i)a[i]=f.real(i);
    }
};
Ifd directory(Reader r,unsigned p,unsigned& entries){
    require(p>=8&&!(p&1));
    unsigned n=r.get(p,2);
    require(n&&n<=4096-entries);entries+=n;
    Ifd d;d.next=r.get(U(p)+2+12*n);
    constexpr unsigned sizes[]{0,1,1,2,4,8,1,1,2,4,8,4,8,4};
    for(unsigned i=0;i<n;++i){
        U off=U(p)+2+12*i;
        unsigned tag=r.get(off,2),type=r.get(off+2,2),count=r.get(off+4);
        if(type>=std::size(sizes)||!type)continue;
        U length=U(count)*sizes[type];
        U start=length<=4?off+8:r.get(off+8);
        require(d.fields.emplace(tag,Field{{r.slice(start,length),r.le},type,count}).second,"Duplicate DNG tag");
    }
    return d;
}
double temperature(unsigned code){
    switch(code){
    case 17:case 3:return 2856;
    case 18:return 4874;
    case 19:return 6774;
    case 20:return 5503;
    case 21:return 6504;
    case 22:return 7504;
    case 23:return 5003;
    default:return 0;
    }
}
void camera(const Ifd& d,raw::Camera& c){
    c.matrix=d.has(50721);
    d.read(50721,c.color[0]);d.read(50723,c.calibration[0]);
    if(d.has(50722)){
        d.read(50722,c.color[1]);d.read(50724,c.calibration[1]);
        c.illuminant[0]=temperature(d.one(50778));
        c.illuminant[1]=temperature(d.one(50779));
    }
    d.read(50727,c.analog);d.read(50728,c.neutral);
    if(d.has(50730)){
        const auto& ev=d.field(50730,1);
        // Some cameras use 0/0 for unspecified optional BaselineExposure.
        if(ev.type!=10||ev.r.get(0)||ev.r.get(4))c.exposure=std::clamp(ev.real(),-8.,8.);
    }
    for(unsigned i=0;i<3;++i){
        require(c.analog[i]>0&&c.analog[i]<1024);
        if(d.has(50728))require(c.neutral[i]>0&&c.neutral[i]<1024);
    }
}
// Opcode lists use network byte order even in little-endian DNGs.
// Stage-two polynomials and single-plane, phase-specific CFA gain maps.
void gain_map(const Reader& body,unsigned n,raw::Sensor& s){
    const unsigned top=body.get(0),left=body.get(4),bottom=body.get(8),right=body.get(12);
    const unsigned h=body.get(32),w=body.get(36);
    require(s.bayer&&s.channels==1&&s.curves[0].empty()&&top<2&&left<2&&
            bottom==s.bottom-s.top&&right==s.right-s.left&&!body.get(16)&&body.get(20)==1&&
            body.get(24)==2&&body.get(28)==2&&body.get(72)==1&&w&&h&&w<=1024&&h<=1024&&n==76+4*w*h);
    auto& m=s.gain_maps[2*top+left];
    require(m.gains.empty());
    auto real=[&](unsigned p){
        auto v=std::bit_cast<double>((U(body.get(p))<<32)|body.get(p+4));
        require(std::abs(v)<=16);
        return v;
    };
    auto dy=real(40),dx=real(48);
    require(dx>=1e-9&&dy>=1e-9);
    m.width=w;m.height=h;
    m.scale_x=1./(right*dx);m.scale_y=1./(bottom*dy);
    m.origin_y=real(56)/dy;m.origin_x=real(64)/dx;
    m.gains.resize(w*h);
    for(unsigned i=0;i<w*h;++i){
        float v=std::bit_cast<float>(body.get(76+4*i));
        require(v>0&&v<=64);
        m.gains[i]=v;
    }
    s.has_gains=true;
}
void opcodes(const Ifd& d,unsigned tag,raw::Sensor& s){
    if(!d.has(tag)||!d.fields.at(tag).n)return;
    Reader r{d.field(tag).r.data,false};
    auto count=r.get(0);require(count<=256);
    U p=4;
    for(unsigned i=0;i<count;++i){
        auto op=r.get(p),flags=r.get(p+8),n=r.get(p+12);
        Reader body{r.slice(p+16,n),false};p+=16+U(n);
        if(op==5&&tag==51008&&!(flags&1)){
            // FixBadPixelsList. Coordinates are absolute sensor sites.
            auto points=body.get(4);
            require(s.bayer&&body.get(0)<=3&&!body.get(8)&&!s.fix_constant&&s.bad_sites.empty()&&
                    points<=65536&&n==12+points*8);
            for(unsigned j=0;j<points;++j){
                unsigned y=body.get(12+j*8),x=body.get(16+j*8);
                require(x<s.width&&y<s.height);
                s.bad_sites.push_back(y*s.width+x);
            }
            std::sort(s.bad_sites.begin(),s.bad_sites.end());
            continue;
        }
        if(op==7&&tag==51008&&!(flags&1)){
            // A phase-specific MapTable precedes black subtraction and gains.
            unsigned top=body.get(0),left=body.get(4),entries=body.get(32);
            require(s.bayer&&s.linear.empty()&&top<2&&left<2&&body.get(8)==s.height&&
                    body.get(12)==s.width&&!body.get(16)&&body.get(20)==1&&body.get(24)==2&&
                    body.get(28)==2&&entries&&entries<=65536&&n==36+2*entries);
            auto &table=s.phase_tables[2*top+left];
            require(table.empty());
            table.resize(entries);
            for(unsigned j=0;j<entries;++j)table[j]=std::uint16_t(body.get(36+2*j,2));
            continue;
        }
        if(op==4&&tag==51008&&!(flags&1)){
            require(n==8&&s.bayer&&body.get(4)<=3&&body.get(0)<=65535&&!s.fix_constant&&s.bad_sites.empty());
            s.fix_constant=true;s.bad_sample=body.get(0);
            continue;
        }
        if(op==1&&tag==51022&&!(flags&1)){
            auto planes=body.get(0);
            require(!s.warp&&(planes==1||planes==3)&&n==20+48*planes&&s.bayer);
            auto real=[&](unsigned offset){
                double v=std::bit_cast<double>((U(body.get(offset))<<32)|body.get(offset+4));
                require(std::abs(v)<=64);
                return v;
            };
            for(unsigned c=0;c<3;++c)for(unsigned j=0;j<6;++j)
                s.distortion[c][j]=real(4+48*(c%planes)+8*j);
            s.warp_x=real(n-16);s.warp_y=real(n-8);
            require(s.warp_x>=0&&s.warp_x<=1&&s.warp_y>=0&&s.warp_y<=1);
            s.warp=true;
            continue;
        }
        if(op==9&&tag==51022&&!(flags&1)){
            // A stage-three interleaved, full-frame map applies to linear RGB.
            unsigned h=body.get(32),w=body.get(36);
            require(s.bayer&&!s.rgb_gain.width&&body.get(0)<body.get(8)&&body.get(4)<body.get(12)&&
                    body.get(8)<=s.bottom-s.top&&body.get(12)<=s.right-s.left&&
                    !body.get(16)&&body.get(20)==3&&body.get(24)==1&&body.get(28)==1&&
                    w&&h&&w<=512&&h<=512&&body.get(72)==3&&n==76+12*w*h);
            auto real=[&](unsigned offset){
                auto v=std::bit_cast<double>((U(body.get(offset))<<32)|body.get(offset+4));
                require(std::abs(v)<=16);
                return v;
            };
            auto dy=real(40),dx=real(48);
            require(dx>=1e-9&&dy>=1e-9);
            auto& m=s.rgb_gain;
            m.width=w;m.height=h;
            // AreaSpec clips the operation. Map spacing is relative to
            // the entire stage-three image, including its masked margins.
            m.top=body.get(0);m.left=body.get(4);m.bottom=body.get(8);m.right=body.get(12);
            m.scale_x=1/(dx*(s.right-s.left));m.scale_y=1/(dy*(s.bottom-s.top));
            m.origin_x=real(64)/dx;m.origin_y=real(56)/dy;
            m.gains.resize(3*w*h);
            for(unsigned j=0;j<3*w*h;++j){
                auto g=std::bit_cast<float>(body.get(76+4*j));
                require(g>0&&g<=64);
                m.gains[j]=g;
            }
            s.gain_after_warp=s.warp;
            continue;
        }
        if(op==3&&(tag==51022||tag==51008)&&!(flags&1)){
            require(!s.warp&&!s.rgb_gain.width);
            require(n==56&&!s.inverse_radius2);
            auto real=[&](unsigned offset){
                return std::bit_cast<double>((U(body.get(offset))<<32)|body.get(offset+4));
            };
            for(unsigned j=0;j<5;++j){
                s.radial[j]=real(8*j);
                require(std::abs(s.radial[j])<=1024);
            }
            double x=real(40),y=real(48);
            require(x>=0&&x<=1&&y>=0&&y<=1);
            double w=s.right-s.left,h=s.bottom-s.top;
            s.center_x=s.left+w*x;s.center_y=s.top+h*y;
            double dx=w*std::max(x,1-x),dy=h*std::max(y,1-y);
            s.inverse_radius2=1./(dx*dx+dy*dy);
            continue;
        }
        if(op==9&&tag==51009&&!(flags&1)){gain_map(body,n,s);continue;}
        if(op!=8||tag!=51009){require(flags&1,"Required DNG opcode");continue;}
        require(!s.has_gains);
        auto first=body.get(16),planes=body.get(20),degree=body.get(32);
        require(!body.get(0)&&!body.get(4)&&body.get(8)==s.height&&body.get(12)==s.width&&
                first<s.channels&&planes&&planes<=s.channels-first&&body.get(24)==1&&body.get(28)==1&&
                degree<=8&&n==36+8*(degree+1));
        double coeff[9]{};
        for(unsigned k=0;k<=degree;++k){
            coeff[k]=std::bit_cast<double>((U(body.get(36+8*k))<<32)|body.get(40+8*k));
            require(std::abs(coeff[k])<=1e6);
        }
        for(unsigned a=first;a<first+planes;++a){
            auto& curve=s.curves[a];require(curve.empty());curve.resize(65536);
            for(unsigned v=0;v<65536;++v){
                double t=0;
                for(unsigned k=degree+1;k;--k)t=t*(v/65535.)+coeff[k-1];
                curve[v]=float(std::clamp(t,0.,1.));
            }
        }
    }
    require(p==r.data.size());
}
void sensor(const Ifd& d,raw::Sensor& s){
    s.width=d.one(256);s.height=d.one(257);
    s.bayer=d.one(262)==32803;
    s.channels=d.one(277,1);
    require((s.channels==1||(!s.bayer&&s.channels==3))&&s.width&&s.height&&
            s.width<=65536&&s.height<=65536&&U(s.width)*s.height<=64*Mi&&
            U(s.width)*s.height*s.channels<=150*Mi,"DNG sensor dimensions");
    auto& bits=d.field(258,s.channels);s.depth=bits.number();
    require(s.depth>=8&&s.depth<=16&&d.one(284,1)==1&&d.one(266,1)==1&&
            d.one(50975,1)==1&&!d.has(50974)&&!d.has(338));
    for(unsigned c=0;c<s.channels;++c){
        require(bits.number(c)==s.depth);
        if(d.has(339))require(d.field(339,s.channels).number(c)==1);
    }
    if(s.bayer){
        const auto& size=d.field(33421,2);
        require(size.number()==2&&size.number(1)==2&&d.one(50711,1)==1);
        const auto& pattern=d.field(33422,4);
        unsigned counts[3]{};
        for(unsigned i=0;i<4;++i){
            auto a=pattern.number(i);require(a<3);
            if(d.has(50710))a=d.field(50710,3).number(a);
            require(a<3);s.pattern[i]=a;++counts[a];
        }
        require(counts[0]==1&&counts[2]==1&&((s.pattern[0]==1&&s.pattern[3]==1)||
            (s.pattern[1]==1&&s.pattern[2]==1)),"Unsupported CFA");
    }
    s.right=s.width;s.bottom=s.height;
    if(d.has(50829)){
        const auto& a=d.field(50829,4);
        s.top=a.number();s.left=a.number(1);s.bottom=a.number(2);s.right=a.number(3);
    }
    require(s.top<s.bottom&&s.left<s.right&&s.bottom<=s.height&&s.right<=s.width);
    unsigned aw=s.right-s.left,ah=s.bottom-s.top;
    require(!s.bayer||(aw>=2&&ah>=2));
    auto coord=[&](unsigned tag,unsigned i,unsigned def){
        // Some YI bodies write two 0/0 rationals instead of omitting a
        // zero crop origin. No other field may suppress a zero denominator.
        if(tag==50719&&d.has(tag)){
            auto& origin=d.field(tag,2);
            if(origin.type==5&&!origin.r.get(0)&&!origin.r.get(4)&&
               !origin.r.get(8)&&!origin.r.get(12))return 0u;
        }
        double x=d.has(tag)?d.field(tag,2).real(i):double(def);
        require(x>=0&&x<=65536);return unsigned(x+0.5);
    };
    s.x=s.left+coord(50719,0,0);s.y=s.top+coord(50719,1,0);
    s.w=coord(50720,0,aw);s.h=coord(50720,1,ah);
    require(s.w&&s.h&&s.x+s.w<=s.right&&s.y+s.h<=s.bottom,"DNG crop");
    if(d.has(50712)){
        const auto& lut=d.field(50712);
        require(lut.n<=65536&&lut.type==3);
        for(unsigned i=0;i<lut.n;++i)s.linear.push_back(static_cast<std::uint16_t>(lut.number(i)));
    }
    if(d.has(50713)){
        auto& f=d.field(50713);
        require(f.n==2||(f.n==1&&f.number()==1&&!s.bayer&&s.channels==1));
        s.black_h=f.number();s.black_w=f.n==1?1:f.number(1);
        require(s.black_h&&s.black_w&&s.black_h<=64&&s.black_w<=64);
    }
    s.black.resize(s.black_w*s.black_h*s.channels);d.read(50714,s.black);
    if(d.has(50715)){s.delta_h.resize(aw);d.read(50715,s.delta_h);}
    if(d.has(50716)){s.delta_v.resize(ah);d.read(50716,s.delta_v);}
    for(unsigned c=0;c<s.channels;++c){
        s.white[c]=d.has(50717)?d.field(50717,s.channels).real(c):double((1u<<s.depth)-1);
        require(s.white[c]>0&&s.white[c]<=65535);
    }
    for(unsigned t:{51008,51009,51022})opcodes(d,t,s);
}
bool extendedFrame(B data){
    if(data.size()<4||data[0]!=255||data[1]!=216)return false;
    size_t pos=2;
    while(pos<data.size()&&data[pos]==255){
        do{++pos;}while(pos<data.size()&&data[pos]==255);
        if(data.size()-pos<3)return false;
        const auto id=data[pos++];
        if(id==0xc1)return true;
        if(id!=0xfe&&id!=0xdb&&id!=0xc4&&id!=0xdd&&(id<0xe0||id>0xef))return false;
        size_t length=256u*data[pos]+data[pos+1];
        if(length<2||length>data.size()-pos)return false;
        pos+=length;
    }
    return false;
}
struct Layout {
    Reader file;
    Ifd raw;
    raw::Sensor s;
    DngInfo info{};
    unsigned tw=0,th=0,nx=0,ny=0,predictor=1;
    bool tiled=false,legacy=false;
    B block(unsigned i)const{
        auto offset=raw.field(tiled?324:273).number(i);
        auto size=raw.field(tiled?325:279).number(i);
        require(offset>=8&&size);
        // L2D-20c counts only the active pixels, but stores complete rows.
        // Accept this discrepancy only on a single, final, sector-aligned strip.
        if(!tiled&&ny==1&&info.compression==1&&s.bayer&&s.depth==16&&
           s.width==5376&&s.height==3956&&s.left==0&&s.right==5280&&
           size==s.right*s.height*2&&offset%512==0&&file.data.size()==offset+U(s.width)*s.height*2)
            size=s.width*s.height*2;
        return file.slice(offset,size);
    }
    void preview(const Ifd& d){
        if(!(d.one(254)&1)||d.one(259)!=7||!d.has(273)||!d.has(279)||
           d.field(273).n!=1||d.field(279).n!=1)return;
        unsigned w=d.one(256),h=d.one(257);
        if(!w||!h||U(w)*h>16*Mi||U(w)*h<=U(info.preview_width)*info.preview_height)return;
        auto bytes=file.slice(d.one(273),d.one(279));
        if(bytes.size()<4||bytes[0]!=255||bytes[1]!=216)return;
        info.preview=bytes;info.preview_width=w;info.preview_height=h;
        info.preview_orientation=d.one(274,s.orientation);
    }
    explicit Layout(B b):file{b,!b.empty()&&b[0]=='I'}{
        require(b.size()<=256*Mi&&has_dng_signature(b));
        unsigned root=file.get(4);
        auto main=directory(file,root,info.entries);
        auto& version=main.field(50706);
        // Some DJI writers append a single NUL to both version byte arrays.
        require(version.type==1&&(version.n==4||(version.n==5&&!version.number(4)))&&version.number()==1);
        legacy=version.number(1)<1;
        if(main.has(50707)){
            auto& v=main.field(50707);
            require(v.type==1&&(v.n==4||(v.n==5&&!v.number(4)))&&v.number()==1&&v.number(1)<=7);
        }
        std::vector<Ifd> dirs{main};
        std::vector<unsigned> offsets{root};
        for(unsigned i=0;i<dirs.size();++i){
            auto push=[&](unsigned p){
                require(p&&offsets.size()<32&&std::find(offsets.begin(),offsets.end(),p)==offsets.end(),"DNG directory chain");
                offsets.push_back(p);
            };
            auto& d=dirs[i];
            if(d.next)push(d.next);
            if(d.has(330)){
                auto& sub=d.field(330);require(sub.n<=31);
                for(unsigned k=0;k<sub.n;++k)push(sub.number(k));
            }
            while(dirs.size()<offsets.size())dirs.push_back(directory(file,offsets[dirs.size()],info.entries));
        }
        for(auto& d:dirs){
            auto photo=d.one(262);
            if(d.one(254)==0&&(photo==32803||photo==34892)){
                require(raw.fields.empty(),"Ambiguous DNG master");raw=d;
            }
        }
        require(!raw.fields.empty(),"Missing DNG master");
        s.orientation=raw.one(274,main.one(274,1));require(s.orientation>=1&&s.orientation<=8);
        sensor(raw,s);camera(main,s.camera);
        info.width=s.width;info.height=s.height;info.crop_width=s.w;info.crop_height=s.h;
        info.channels=s.channels;info.orientation=s.orientation;info.depth=s.depth;info.bayer=s.bayer;
        info.compression=raw.one(259,1);predictor=raw.one(317,1);
        switch(info.compression){
        case 1:case 5:case 7:case 8:case 32946:case 32773:break;
        case 34892:require(s.channels==3&&s.depth==8);break;
        default:require(false,"Unsupported DNG compression");
        }
        require(predictor==1||(predictor==2&&(s.depth==8||s.depth==16)&&
            (info.compression==5||info.compression==8||info.compression==32946)));
        tiled=raw.has(324);
        require(tiled!=raw.has(273)&&tiled==raw.has(325)&&tiled!=raw.has(279));
        tw=tiled?raw.one(322):s.width;th=tiled?raw.one(323):std::min(s.height,raw.one(278,s.height));
        require(tw&&th&&tw<=65536&&th<=65536);
        nx=(s.width+tw-1)/tw;ny=(s.height+th-1)/th;
        bool singleRgb=!tiled&&ny==1&&s.channels==3&&info.compression==7;
        require(U(nx)*ny<=65536&&U(tw)*th*s.channels<=(singleRgb?150:96)*Mi);
        info.reduced_dng=singleRgb&&s.width%4==0&&s.height%4==0&&s.width==s.w&&s.height==s.h&&
            s.linear.empty()&&s.delta_h.empty()&&s.delta_v.empty()&&s.curves[0].empty()&&
            s.curves[1].empty()&&s.curves[2].empty()&&!s.warp&&!s.has_gains&&!s.rgb_gain.width&&
            std::all_of(s.black.begin(),s.black.end(),[](double x){return x==0;});
        info.work_pixels=tiled?U(nx)*ny*tw*th:U(s.width)*s.height;
        require(info.work_pixels*s.channels<=(singleRgb?150:128)*Mi);
        raw.field(tiled?324:273,nx*ny);raw.field(tiled?325:279,nx*ny);
        U total=0;
        for(unsigned i=0;i<nx*ny;++i)total+=block(i).size();
        require(total<=b.size(),"Repeated DNG data");
        for(auto& d:dirs)preview(d);
    }
    void read(unsigned i){
        unsigned x0=(i%nx)*tw,y0=(i/nx)*th;
        unsigned rows=tiled?th:std::min(th,s.height-y0);
        const unsigned stride=tw*s.channels;
        const unsigned used=std::min(s.width-x0,tw)*s.channels;
        const unsigned row=(stride*s.depth+7)/8;
        U size=U(row)*rows;
        B bytes=block(i);
        std::vector<std::uint8_t> buffer;
        std::vector<std::uint16_t> jpeg;
        Image lossy;
        switch(info.compression){
        case 7:{
            unsigned precision=s.depth,w=stride,h=rows;
            if(s.bayer&&bytes.size()>=13&&bytes[2]==255&&bytes[3]==195){
                // iPhone stores 12-bit SOF3 data in a 16-bit DNG container.
                if(precision==16&&(bytes[6]==12||bytes[6]==14)&&s.white[0]<(1u<<bytes[6]))
                    precision=bytes[6];
                // Blackmagic groups adjacent sensor rows into a single scanline.
                if(rows%2==0&&unsigned(bytes[7])*256+bytes[8]==rows/2){
                    w*=2;h/=2;
                }
            }
            // Some drone writers round a single SOF3 tile up to a sector.
            // The decoder still verifies the exact EOI after all samples.
            if(tiled&&nx==1&&ny==1&&s.bayer&&s.depth==16&&bytes.size()%512==0&&
               bytes.size()>4096&&bytes[2]==255&&bytes[3]==195){
                for(size_t j=2;j<4096;++j)
                    if(bytes[bytes.size()-j]==255&&bytes[bytes.size()-j+1]==217){
                        bytes=bytes.first(bytes.size()-j+2);break;
                    }
            }
            // Extended sequential 12-bit CinemaDNG packs each pair of
            // Bayer rows into a single JPEG row. Do not quantize to BGRA.
            if(s.bayer&&tiled&&s.depth==12&&s.linear.size()==4096&&extendedFrame(bytes)){
                require(rows%2==0);
                jpeg=decode_jpeg_sensor(bytes,tw*2,rows/2);
            }else jpeg=raw::lossless_jpeg(bytes,w,h,precision,legacy);
            break;
        }
        case 34892:
            // DNG lossy JPEG uses a baseline YCbCr stream inside each RGB tile.
            lossy=decode_jpeg_tiff(bytes,{},tw,rows,6,1,1);break;
        case 5:require(size<=64*Mi);buffer=decode_tiff_lzw(bytes,size);break;
        case 32773:require(size<=64*Mi);buffer=decode_tiff_packbits(bytes,row,rows);break;
        case 8:case 32946:buffer=deflate::inflate_zlib(bytes,size);break;
        default:
            // Leica includes the last partial sector in a single packed strip.
            if(!tiled&&ny==1&&s.depth==14&&bytes.size()==((size+511)/512)*512)
                bytes=bytes.first(static_cast<std::size_t>(size));
            // Sigma fp appends an eight-byte trailer to 8-bit linearized strips.
            if(!tiled&&ny==1&&s.bayer&&((s.depth==8&&s.linear.size()==256&&bytes.size()==size+8)||
               (s.depth==12&&s.warp&&s.rgb_gain.width&&bytes.size()==size+12)))
                bytes=bytes.first(static_cast<std::size_t>(size));
            require(bytes.size()==size,"DNG uncompressed byte count");
        }
        if(predictor==2)undo_tiff_predictor2(buffer,row,s.depth,s.channels,file.le);
        if(!buffer.empty())bytes=buffer;
        for(unsigned y=0;y<rows&&y+y0<s.height;++y){
            auto dst=s.samples.data()+(std::size_t(y+y0)*s.width+x0)*s.channels;
            if(!jpeg.empty()){std::copy_n(jpeg.data()+std::size_t(y)*stride,used,dst);continue;}
            if(!lossy.pixels.empty()){
                auto p=lossy.pixels.data()+std::size_t(y)*tw*4;
                for(unsigned x=0;x<used;x+=3,p+=4){dst[x]=p[2];dst[x+1]=p[1];dst[x+2]=p[0];}
                continue;
            }
            auto p=bytes.data()+std::size_t(y)*row;
            if(s.depth==16){
                for(unsigned x=0;x<used;++x,p+=2)dst[x]=std::uint16_t(file.le?p[0]+256*p[1]:p[1]+256*p[0]);
            }else if(s.depth==8)std::copy_n(p,used,dst);
            else{
                unsigned cache=0,left=0;
                for(unsigned x=0;x<used;++x){
                    while(left<s.depth){cache=cache*256+*p++;left+=8;}
                    left-=s.depth;dst[x]=std::uint16_t((cache>>left)&((1u<<s.depth)-1));
                }
            }
        }
    }
};
}
bool has_dng_signature(B bytes) noexcept{
    if(bytes.size()<8||bytes[0]!=bytes[1]||(bytes[0]!='I'&&bytes[0]!='M'))return false;
    Reader r{bytes,bytes[0]=='I'};
    if(r.get(2,2)!=42)return false;
    U p=r.get(4);
    if(p<8||p+2>bytes.size())return false;
    auto n=r.get(p,2);
    if(n>4096||p+2+12*n>bytes.size())return false;
    for(unsigned i=0;i<n;++i)if(r.get(p+2+12*i,2)==50706)return true;
    return false;
}
DngInfo dng_info(B b){return Layout(b).info;}
static raw::Sensor unpackLayout(Layout& layout){
    auto& s=layout.s;
    if(!layout.tiled&&layout.ny==1&&s.channels==3&&layout.info.compression==7&&
       layout.info.work_pixels*3>64*Mi){
        s.samples=raw::lossless_jpeg(layout.block(0),s.width*3,s.height,s.depth,layout.legacy,3);
    }else{
        s.samples.resize(std::size_t(s.width)*s.height*s.channels);
        for(unsigned i=0;i<layout.nx*layout.ny;++i)layout.read(i);
    }
    for(unsigned i:s.bad_sites){
        unsigned x=i%s.width,y=i/s.width,total=0,count=0;
        auto add=[&](unsigned j){
            if(!std::binary_search(s.bad_sites.begin(),s.bad_sites.end(),j)){total+=s.samples[j];++count;}
        };
        if(x>=2)add(i-2);
        if(x+2<s.width)add(i+2);
        if(y>=2)add(i-2*s.width);
        if(y+2<s.height)add(i+2*s.width);
        if(count)s.samples[i]=std::uint16_t((total+count/2)/count);
    }
    for(unsigned phase=0;phase<4;++phase){
        const auto& table=s.phase_tables[phase];
        if(!table.empty())for(unsigned y=phase/2;y<s.height;y+=2)
            for(unsigned x=phase%2;x<s.width;x+=2){
                auto &v=s.samples[y*s.width+x];
                v=table[std::min<size_t>(v,table.size()-1)];
            }
    }
    if(s.fix_constant&&std::find(s.samples.begin(),s.samples.end(),s.bad_sample)!=s.samples.end()){
        // Only measured neighbours of the same CFA colour contribute. Keep
        // repaired sites out of subsequent estimates in a defect cluster.
        std::vector<std::uint16_t> ring(3*s.width);
        auto row=[&](unsigned y){return ring.data()+(y%3)*s.width;};
        for(unsigned y=s.top;y<s.bottom;++y){
            auto dst=s.samples.data()+y*s.width;
            std::copy_n(dst,s.width,row(y));
            for(unsigned x=s.left;x<s.right;++x){
                if(dst[x]!=s.bad_sample)continue;
                unsigned total=0,count=0;
                auto add=[&](unsigned v){if(v!=s.bad_sample){total+=v;++count;}};
                if(x>=s.left+2)add(row(y)[x-2]);
                if(x+2<s.right)add(dst[x+2]);
                if(y>=s.top+2)add(row(y-2)[x]);
                if(y+2<s.bottom)add(dst[x+2*s.width]);
                if(count)dst[x]=std::uint16_t((total+count/2)/count);
            }
        }
    }
    if(!s.linear.empty())for(auto& v:s.samples)v=s.linear[std::min<std::size_t>(v,s.linear.size()-1)];
    return std::move(s);
}
raw::Sensor raw::unpack_dng(B b){
    Layout layout(b);
    return unpackLayout(layout);
}
Image reduced_dng(B b,unsigned edge){
    Layout layout(b);
    auto &s=layout.s;
    if(!layout.info.reduced_dng||layout.info.work_pixels*3<=64*Mi)
        return raw::render_dng_thumbnail(unpackLayout(layout),edge);
    s.samples=raw::lossless_jpeg(layout.block(0),s.width*3,s.height,s.depth,layout.legacy,3,false,0,false,true);
    s.width=s.right=s.w=s.w/4;
    s.height=s.bottom=s.h=s.h/4;
    return raw::render_dng_thumbnail(s,edge);
}
Image decode_dng(B b){return raw::render(raw::unpack_dng(b));}
}
