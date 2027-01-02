#include "dng.hpp"
#include "tiff.hpp"
#include "raw.hpp"
#include "raw_parallel.hpp"
#include "raw_jpeg.hpp"
#include "deflate.hpp"
#include "jpeg.hpp"
#include "jxl.hpp"
#include "tiff_lzw.hpp"
#include "tiff_packbits.hpp"
#include "tiff_predictor.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string_view>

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
    unsigned one(unsigned tag,unsigned fallback=0)const{
        if(!has(tag))return fallback;
        const auto& f=field(tag,1);
        // A few CinemaDNG writers encode NewSubfileType as SLONG.
        if(tag==254&&f.type==9&&f.r.get(0)<=0x7fffffff)return f.r.get(0);
        return f.number();
    }
    template<class A> void read(unsigned tag,A& a)const{
        if(!has(tag))return;
        auto& f=field(tag,static_cast<unsigned>(a.size()));
        for(unsigned i=0;i<a.size();++i)a[i]=f.real(i);
    }
};
// Seekable thumbnail input. Borrow the caller's prefix, then fetch only
// outlying metadata. Owners stay alive while Layout borrows the fields.
struct IndexReads {
    TiffInput source;
    std::vector<std::vector<std::uint8_t>> storage;
    U left=Mi;
    unsigned offset{},size{};
    B read(B prefix,U at,U length){
        if(at<=prefix.size()&&length<=prefix.size()-at)return prefix.subspan(at,length);
        require(at<=source.length&&length<=source.length-at&&length<=left&&storage.size()<128);
        left-=length;
        auto& data=storage.emplace_back(static_cast<std::size_t>(length));
        source.read(source.context,at,data);
        return data;
    }
};
Ifd directory(Reader r,unsigned p,unsigned& entries,bool pentax=false,unsigned base=0,IndexReads* index=nullptr){
    // Later exposures can start immediately after an odd-sized JPEG.
    require(p>=8&&(pentax||!(p&1)));
    auto range=[&](U at,U length){return index?index->read(r.data,at,length):r.slice(at,length);};
    unsigned n=Reader{range(p,2),r.le}.get(0,2);
    require(n&&n<=4096-entries);entries+=n;
    Reader table{range(U(p)+2,12*n+4),r.le};
    Ifd d;d.next=table.get(12*n);
    constexpr unsigned sizes[]{0,1,1,2,4,8,1,1,2,4,8,4,8,4};
    for(unsigned i=0;i<n;++i){
        unsigned off=12*i;
        unsigned tag=table.get(off,2),type=table.get(off+2,2),count=table.get(off+4);
        if(type>=std::size(sizes)||!type)continue;
        U length=U(count)*sizes[type];
        // ProRAW's optional profile gain table can occupy several MiB.
        // Its contents are never used to decode an in-camera JPEG.
        const auto at=length<=4?0u:table.get(off+8);
        if(index&&(tag==52525||tag==52544)&&length>4){
            require(at<=index->source.length&&length<=index->source.length-at);
            require(d.fields.emplace(tag,Field{{{},r.le},type,count}).second,"Duplicate DNG tag");
            continue;
        }
        auto value=length<=4?table.slice(off+8,length):range(U(at)-base,length);
        require(d.fields.emplace(tag,Field{{value,r.le},type,count}).second,"Duplicate DNG tag");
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
    // Per-body corrections apply only to the matching reference profile.
    auto signature=[&](unsigned tag){
        if(!d.has(tag))return B{};
        auto bytes=d.field(tag).r.data;
        while(!bytes.empty()&&!bytes.back())bytes=bytes.first(bytes.size()-1);
        return bytes;
    };
    const bool matched=std::ranges::equal(signature(50931),signature(50932));
    d.read(50721,c.color[0]);
    if(matched)d.read(50723,c.calibration[0]);
    if(d.has(50722)){
        d.read(50722,c.color[1]);
        if(matched)d.read(50724,c.calibration[1]);
        c.illuminant[0]=temperature(d.one(50778));
        c.illuminant[1]=temperature(d.one(50779));
    }
    d.read(50727,c.analog);d.read(50728,c.neutral);
    if(c.matrix&&!d.has(50728)&&d.has(50729)){
        const auto& xy=d.field(50729,2);
        raw::set_white_xy(c,xy.real(),xy.real(1));
    }
    // Optional forward matrices must map a neutral reference patch to
    // PCS white. Keep the inverse ColorMatrix path on malformed profiles.
    auto forward=[&](unsigned tag,raw::Matrix& m){
        auto pos=d.fields.find(tag);
        if(pos==d.fields.end()||pos->second.type!=10||pos->second.n!=9)return false;
        const auto& f=pos->second;
        constexpr double target[]{.9642,1,.8249};
        for(unsigned k=0;k<9;++k){
            if(!f.r.get(8*k+4))return false;
            m[k]=f.real(k);
            if(std::abs(m[k])>16)return false;
        }
        for(unsigned i=0;i<3;++i){
            double sum=m[i*3]+m[i*3+1]+m[i*3+2];
            if(std::abs(sum-target[i])>.015)return false;
            for(unsigned j=0;j<3;++j)m[i*3+j]*=target[i]/sum;
        }
        return true;
    };
    if(c.matrix&&forward(50964,c.forward[0])){
        if(d.has(50722))c.has_forward=forward(50965,c.forward[1]);
        else{c.forward[1]=c.forward[0];c.has_forward=true;}
    }
    if(d.has(50730)){
        const auto& ev=d.field(50730,1);
        // Some cameras use 0/0 for unspecified optional BaselineExposure.
        if(ev.type!=10||ev.r.get(0)||ev.r.get(4))c.exposure=std::clamp(ev.real(),-8.,8.);
    }
    if(d.has(51109)){
        const auto& offset=d.field(51109,1);
        if(offset.type==10&&offset.r.get(4))c.exposure=std::clamp(c.exposure+offset.real(),-8.,8.);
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
    const bool shared=body.get(24)==1&&body.get(28)==1;
    const unsigned aw=s.right-s.left,ah=s.bottom-s.top;
    require(s.bayer&&s.channels==1&&s.curves[0].empty()&&!body.get(16)&&body.get(20)==1&&
            body.get(72)==1&&w&&h&&w<=1024&&h<=1024&&n==76+4*w*h&&!s.shared_gain);
    if(shared){
        require(!s.has_gains&&top<bottom&&left<right&&bottom<=ah&&right<=aw);
        s.shared_gain=true;
    }else require(body.get(24)==2&&body.get(28)==2&&top<2&&left<2&&bottom==ah&&right==aw);
    const unsigned phase=shared?0:2*top+left;
    s.correction_split[phase]=unsigned(s.axis.size());
    auto& m=s.gain_maps[phase];
    m.left=left;m.top=top;m.right=right;m.bottom=bottom;
    require(m.gains.empty());
    auto real=[&](unsigned p){
        auto v=std::bit_cast<double>((U(body.get(p))<<32)|body.get(p+4));
        require(std::abs(v)<=16);
        return v;
    };
    auto dy=real(40),dx=real(48);
    require(dx>=1e-9&&dy>=1e-9);
    m.width=w;m.height=h;
    m.scale_x=1./(aw*dx);m.scale_y=1./(ah*dy);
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
        if(op==6&&!(flags&1)){
            // Preserve the original sensor origin for CFA, black levels and
            // calibration grids. Only the visible rectangle changes.
            require(n==16);
            const unsigned x=tag==51008?0:s.left,y=tag==51008?0:s.top;
            const auto t=body.get(0),l=body.get(4),b=body.get(8),r=body.get(12);
            require(t<b&&l<r&&b<=(tag==51008?s.height:s.bottom-y)&&
                    r<=(tag==51008?s.width:s.right-x));
            const auto endX=std::min(s.x+s.w,x+r),endY=std::min(s.y+s.h,y+b);
            s.x=std::max(s.x,x+l);s.y=std::max(s.y,y+t);
            require(s.x<endX&&s.y<endY);
            s.w=endX-s.x;s.h=endY-s.y;
            continue;
        }
        if(op==5&&tag==51008&&s.channels==1){
            // OpcodeList1 coordinates include the optically masked margins.
            // Bound the expanded set as well as the encoded record count.
            const auto points=body.get(4),rects=body.get(8);
            require(body.get(0)<=3&&!s.fix_constant&&s.bad_sites.empty()&&
                    points<=65536&&rects<=65536&&n==12+8*points+16*rects);
            auto& sites=s.bad_sites;
            sites.reserve(points);
            for(unsigned j=0;j<points;++j){
                unsigned y=body.get(12+j*8),x=body.get(16+j*8);
                require(x<s.width&&y<s.height);
                sites.push_back(y*s.width+x);
            }
            for(unsigned j=0;j<rects;++j){
                unsigned k=12+points*8+j*16;
                unsigned t=body.get(k),l=body.get(k+4),b=body.get(k+8),r=body.get(k+12);
                require(t<b&&l<r&&b<=s.height&&r<=s.width&&U(b-t)*(r-l)<=65536-sites.size());
                for(unsigned y=t;y<b;++y)for(unsigned x=l;x<r;++x)sites.push_back(y*s.width+x);
            }
            std::sort(sites.begin(),sites.end());
            sites.erase(std::unique(sites.begin(),sites.end()),sites.end());
            continue;
        }
        if((op==7||op==8)&&(!(flags&1)||(op==8&&tag==51009))){
            const bool stored=tag==51008,colour=tag==51022;
            if(colour)require((s.bayer||s.channels==3)&&s.colour.size()<16);
            const unsigned planes=colour?3:s.channels;
            unsigned width=stored?s.width:s.right-s.left,height=stored?s.height:s.bottom-s.top;
            raw::Sensor::SampleMap area{body.get(0),body.get(4),body.get(8),body.get(12),
                body.get(16),body.get(20),body.get(24),body.get(28),{}};
            if(!(area.top|area.left|area.bottom|area.right)||
               (!stored&&!area.top&&!area.left&&area.bottom==s.height&&area.right==s.width)){
                area.bottom=height;area.right=width;
            }
            require(area.top<area.bottom&&area.bottom<=height&&area.left<area.right&&area.right<=width&&
                    area.plane<planes&&area.planes&&area.planes<=planes-area.plane&&
                    area.rows&&area.cols&&area.rows<=65536&&area.cols<=65536);
            const auto count=body.get(32);
            if(op==7)require(count&&count<=65536&&n==36+2*count);
            else require(count<=8&&n==36+8*(count+1));
            double coeff[9]{};
            if(op==8)for(unsigned k=0;k<=count;++k){
                coeff[k]=std::bit_cast<double>((U(body.get(36+8*k))<<32)|body.get(40+8*k));
                require(std::abs(coeff[k])<=1e6);
            }
            auto lookup=[&](unsigned code){
                if(op==7)return double(body.get(36+2*code,2))/65535.;
                double t=0;
                for(unsigned k=count+1;k;--k)t=t*(code/65535.)+coeff[k-1];
                return std::clamp(t,0.,1.);
            };
            const auto entries=op==7?count:65536u;
            if(colour){
                raw::Sensor::AxisCorrection opArea{area.top,area.left,area.bottom,area.right,
                    area.plane,area.planes,area.rows,area.cols,false,false,{},op==7};
                std::vector<double> polynomial;
                if(op==7){
                    opArea.values.resize(entries);
                    for(unsigned i=0;i<entries;++i)opArea.values[i]=float(lookup(i));
                }else polynomial.assign(coeff,coeff+count+1);
                s.colour.push_back({std::move(opArea),std::move(polynomial)});
            }else if(stored){
                require(s.sample_maps.size()<16);
                area.values.resize(entries);
                for(unsigned j=0;j<entries;++j)area.values[j]=std::uint16_t(lookup(j)*65535+.5);
                s.sample_maps.push_back(std::move(area));
                if(!s.fix_constant&&s.bad_sites.empty())s.before_repair=unsigned(s.sample_maps.size());
            }else{
                std::vector<float> lut(entries);
                for(unsigned j=0;j<entries;++j)lut[j]=float(lookup(j));
                bool full=op==8&&!area.top&&!area.left&&area.bottom==height&&area.right==width&&
                          area.rows==1&&area.cols==1&&!s.has_gains;
                for(unsigned c=area.plane;c<area.plane+area.planes;++c)full&=s.curves[c].empty();
                if(full){
                    for(unsigned c=area.plane;c<area.plane+area.planes;++c){
                        s.curves[c]=lut;
                        s.correction_split[c]=unsigned(s.axis.size());
                    }
                }else{
                    require(s.axis.size()<16);
                    s.axis.push_back({area.top,area.left,area.bottom,area.right,area.plane,area.planes,
                                      area.rows,area.cols,false,false,std::move(lut),true});
                }
            }
            continue;
        }
        if(op==4&&tag==51008&&s.channels==1){
            require(n==8&&s.channels==1&&body.get(4)<=3&&body.get(0)<=65535&&!s.fix_constant&&s.bad_sites.empty());
            s.fix_constant=true;s.bad_sample=body.get(0);
            continue;
        }
        if((op==1||op==2)&&tag==51022&&!(flags&1)){
            const unsigned planes=body.get(0),terms=op==2?4:6;
            require(!s.warp&&(planes==1||planes==3)&&n==20+8*terms*planes&&
                    (s.bayer||s.channels==3||(s.channels==1&&planes==1)));
            s.fisheye=op==2;
            auto real=[&](unsigned offset){
                double v=std::bit_cast<double>((U(body.get(offset))<<32)|body.get(offset+4));
                require(std::abs(v)<=64);
                return v;
            };
            for(unsigned c=0;c<3;++c)for(unsigned j=0;j<terms;++j)
                s.distortion[c][j]=real(4+8*terms*(c%planes)+8*j);
            s.warp_x=real(n-16);s.warp_y=real(n-8);
            require(s.warp_x>=0&&s.warp_x<=1&&s.warp_y>=0&&s.warp_y<=1);
            s.warp_position=unsigned(s.colour.size());
            s.warp=true;
            continue;
        }
        if(op==9&&tag==51022&&!(flags&1)){
            // Map planes refer to absolute image planes. A single map
            // plane is shared across the selected channels.
            unsigned h=body.get(32),w=body.get(36),channels=body.get(72);
            const unsigned first=body.get(16),planes=body.get(20);
            unsigned bottom=body.get(8),right=body.get(12);
            if(!(body.get(0)|body.get(4)|bottom|right)){
                bottom=s.bottom-s.top;right=s.right-s.left;
            }
            require((s.bayer||s.channels==3)&&body.get(0)<bottom&&body.get(4)<right&&
                    bottom<=s.bottom-s.top&&right<=s.right-s.left&&
                    first<3&&planes&&planes<=3-first&&body.get(24)&&body.get(28)&&
                    (channels==1||channels==3||(channels==2&&first+planes<=2))&&
                    w&&h&&w<=512&&h<=512&&n==76+4*channels*w*h);
            auto real=[&](unsigned offset){
                auto v=std::bit_cast<double>((U(body.get(offset))<<32)|body.get(offset+4));
                require(std::abs(v)<=16);
                return v;
            };
            auto dy=real(40),dx=real(48);
            require(dx>=1e-9&&dy>=1e-9);
            const bool extra=s.rgb_gain.width!=0;
            if(extra){
                require(s.colour.size()<16);
                s.colour.push_back({});
            }
            auto& m=extra?s.colour.back().gain:s.rgb_gain;
            m.first=first;m.planes=planes;m.channels=channels;
            m.rows=body.get(24);m.cols=body.get(28);
            m.width=w;m.height=h;
            // AreaSpec clips the operation. Map spacing is relative to
            // the entire stage-three image, including its masked margins.
            m.top=body.get(0);m.left=body.get(4);m.bottom=bottom;m.right=right;
            m.scale_x=1/(dx*(s.right-s.left));m.scale_y=1/(dy*(s.bottom-s.top));
            m.origin_x=real(64)/dx;m.origin_y=real(56)/dy;
            m.gains.resize(channels*w*h);
            for(unsigned j=0;j<channels*w*h;++j){
                auto g=std::bit_cast<float>(body.get(76+4*j));
                require(g>0&&g<=64);
                m.gains[j]=g;
            }
            if(!extra){
                s.gain_position=unsigned(s.colour.size());
                s.gain_after_warp=s.warp;
            }
            continue;
        }
        if(op==3&&(tag==51022||tag==51008)&&!(flags&1)){
            require(n==56&&!s.inverse_radius2);
            if(s.warp||s.rgb_gain.width||!s.colour.empty()){
                require(tag==51022&&(s.bayer||s.channels==3)&&s.colour.size()<16);
                s.colour.push_back({});
                s.colour.back().vignette=s.ordered_radial=true;
            }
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
        if((tag==51009||(tag==51022&&!(flags&1)))&&op>=10&&op<=13){
            const auto planes=tag==51022?3u:s.channels;
            if(tag==51022)require(s.bayer||s.channels==3);
            // DeltaPerRow, DeltaPerColumn, ScalePerRow, ScalePerColumn.
            // The vector contains only the sites selected by the pitch.
            raw::Sensor::AxisCorrection a{body.get(0),body.get(4),body.get(8),body.get(12),
                body.get(16),body.get(20),body.get(24),body.get(28),bool(op&1),op>=12,{}};
            if(!(a.top|a.left|a.bottom|a.right)){a.bottom=s.bottom-s.top;a.right=s.right-s.left;}
            require(a.top<a.bottom&&a.bottom<=s.bottom-s.top&&a.left<a.right&&a.right<=s.right-s.left&&
                    a.plane<planes&&a.planes&&a.planes<=planes-a.plane&&a.rows&&a.cols&&
                    (tag==51022?s.colour.size():s.axis.size())<16);
            unsigned count=1+(a.column?(a.right-a.left-1)/a.cols:(a.bottom-a.top-1)/a.rows);
            require(body.get(32)==count&&n==36+4*count);
            a.values.reserve(count);
            for(unsigned j=0;j<count;++j){
                float v=std::bit_cast<float>(body.get(36+4*j));
                require(std::isfinite(v));
                a.values.push_back(v);
            }
            if(tag==51022)s.colour.push_back({std::move(a),{}});
            else s.axis.push_back(std::move(a));
            continue;
        }
        if(op==9&&tag==51009&&!(flags&1)){gain_map(body,n,s);continue;}
        require(flags&1,"Required DNG opcode");
    }
    require(p==r.data.size());
}
void sensor(const Ifd& d,raw::Sensor& s,bool separate=false){
    s.width=d.one(256);s.height=d.one(257);
    s.bayer=d.one(262)==32803;
    s.channels=d.one(277,1);
    require((s.channels==1||(!s.bayer&&s.channels==3))&&s.width&&s.height&&
            s.width<=65536&&s.height<=65536&&U(s.width)*s.height<=64*Mi&&
            U(s.width)*s.height*s.channels<=150*Mi,"DNG sensor dimensions");
    auto& bits=d.field(258,s.channels);s.depth=bits.number();
    const bool fp=d.has(339)&&d.field(339,s.channels).number()==3&&
        (s.depth==16||s.depth==24||s.depth==32);
    require(((s.depth>=8&&s.depth<=16)||fp)&&d.one(284,1)==(separate?2u:1u)&&d.one(266,1)==1&&
            d.one(50975,1)==1&&!d.has(50974)&&!d.has(338));
    for(unsigned c=0;c<s.channels;++c){
        require(bits.number(c)==s.depth);
        if(d.has(339))require(d.field(339,s.channels).number(c)==(fp?3u:1u));
    }
    if(s.bayer){
        const auto& size=d.field(33421,2);
        const unsigned side=size.number();
        require((side==2||side==6)&&size.number(1)==side&&d.one(50711,1)==1);
        const auto& pattern=d.field(33422,side*side);
        unsigned counts[3]{};
        for(unsigned i=0;i<side*side;++i){
            auto a=pattern.number(i);require(a<3);
            if(d.has(50710))a=d.field(50710,3).number(a);
            require(a<3);++counts[a];
            if(side==6)s.mosaic6[i]=a;else s.pattern[i]=a;
        }
        if(side==6){
            // CFAPattern is relative to ActiveArea. Accept translated X-Trans
            // phases only. Bayer-only gain opcodes assume a 2x2 grid.
            constexpr char xtrans[]="110112112110201021112110110112021201";
            for(unsigned y=0;y<6&&!s.xtrans;++y)for(unsigned x=0;x<6&&!s.xtrans;++x){
                unsigned i=0;
                while(i<36&&s.mosaic6[i]==unsigned(xtrans[((y+i/6)%6)*6+(x+i%6)%6]-'0'))++i;
                s.xtrans=i==36;
            }
            require(s.xtrans,"Unsupported 6x6 CFA");
        }else require(counts[0]==1&&counts[2]==1&&((s.pattern[0]==1&&s.pattern[3]==1)||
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
        s.white[c]=d.has(50717)?d.field(50717,s.channels).real(c):fp?1.:double((1u<<s.depth)-1);
        require(s.white[c]>0&&s.white[c]<=65535);
    }
    for(unsigned t:{51008,51009,51022})opcodes(d,t,s);
    if(s.xtrans)require(aw>=6&&ah>=6&&!s.has_gains&&
                        std::ranges::all_of(s.curves,[](auto& c){return c.empty();})&&!s.warp&&!s.rgb_gain.width,"X-Trans DNG opcodes");
}
B jpegFrame(B data){
    if(data.size()<4||data[0]!=255||data[1]!=216)return {};
    size_t pos=2;
    while(pos<data.size()&&data[pos]==255){
        do{++pos;}while(pos<data.size()&&data[pos]==255);
        if(data.size()-pos<3)return {};
        const auto id=data[pos++];
        if(id==0xc1||id==0xc3)return data.subspan(pos-1);
        if(id!=0xfe&&id!=0xdb&&id!=0xc4&&id!=0xdd&&(id<0xe0||id>0xef))return {};
        size_t length=256u*data[pos]+data[pos+1];
        if(length<2||length>data.size()-pos)return {};
        pos+=length;
    }
    return {};
}

// FP16 and DNG FP24 have 10/16 explicit fraction bits and exponent
// biases 15/63. Every finite value fits exactly in a binary32 plane.
float sensor_float(unsigned bits,unsigned depth){
    if(depth==32){
        const float v=std::bit_cast<float>(bits);
        require(std::isfinite(v),"Nonfinite DNG sensor value");
        return v;
    }
    const unsigned shift=depth==16?10:16;
    const unsigned mask=depth==16?31:127;
    const unsigned exponent=(bits>>shift)&mask,fraction=bits&((1u<<shift)-1);
    require(exponent!=mask,"Nonfinite DNG sensor value");
    const float v=exponent?std::bit_cast<float>(((exponent+127-mask/2)<<23)|(fraction<<(23-shift))):
        float(fraction)*(depth==16?0x1p-24f:0x1p-78f);
    return bits>>(depth-1)?-v:v;
}

// Optional SDR rendering metadata. Keep the raw samples, profile and
// embedded preview independent. Validate all dimensions before allocation.
void mobileProfile(const Ifd& dir,const Ifd& root,raw::Sensor& s){
    if(s.channels!=3||s.bayer||(!dir.has(52525)&&!dir.has(52544)&&!root.has(52544)))return;
    const bool extended=dir.has(52544)||root.has(52544);
    const auto& map=root.has(52544)?root.fields.at(52544):dir.fields.at(extended?52544:52525);
    if(map.type!=7||map.r.data.empty())return;
    // Some writers use the TIFF order for profile tables, others always
    // use big endian. A nonzero dimension <=4096 has only one valid order.
    Reader r{map.r.data,map.r.le};
    if(r.get(0)>4096)r.le=!r.le;
    auto real=[&](unsigned p){return std::bit_cast<float>(r.get(p));};
    auto wide=[&](unsigned p){
        U hi=r.get(p+(r.le?4:0)),lo=r.get(p+(r.le?0:4));
        return std::bit_cast<double>((hi<<32)|lo);
    };
    raw::Sensor::Profile t;
    t.height=r.get(0);t.width=r.get(4);t.levels=r.get(40);
    require(t.height&&t.width&&t.levels&&t.height<=4096&&t.width<=4096&&t.levels<=65536);
    const U count=U(t.height)*t.width*t.levels;
    unsigned type=extended?r.get(64):3,head=extended?80:64;
    unsigned bytes=type==0?1:type==3?4:2;
    require(type<=3&&count<=16*Mi&&r.data.size()==head+count*bytes);
    t.dy=wide(8);t.dx=wide(16);t.y0=wide(24);t.x0=wide(32);
    require(t.dy>=1e-9&&t.dy<=16&&t.dx>=1e-9&&t.dx<=16&&std::abs(t.y0)<=16&&std::abs(t.x0)<=16);
    for(unsigned j=0;j<5;++j){
        t.weights[j]=real(44+4*j);
        require(std::abs(t.weights[j])<=64);
    }
    if(extended)t.gamma=real(68);
    require(t.gamma>=.25f&&t.gamma<=4);
    float low=0,scale=0;
    if(type<2){
        low=real(72);float high=real(76);
        require(low>=0&&low<=high&&high<=65536);
        scale=(high-low)/(type?65535.f:255.f);
    }
    t.gains.resize(std::size_t(count));
    for(unsigned i=0;i<count;++i){
        auto bits=r.get(head+i*bytes,bytes);
        float v=type<2?low+scale*bits:sensor_float(bits,8*bytes);
        require(v>=0&&v<=65536);
        t.gains[i]=v;
    }
    s.profile=std::move(t);
    if(!root.has(50940)||root.has(52551))return;
    // Build the natural cubic spline once. Interpolate its uniform knots
    // when applying the profile, avoiding a binary search per channel.
    const auto& f=root.fields.at(50940);
    if(f.type!=11||f.n<4||f.n>8192||f.n%2)return;
    struct Point {double x,y,m=0,v=0;};
    std::vector<Point> a;
    for(unsigned i=0;i<f.n;i+=2){
        double x=std::bit_cast<float>(f.r.get(4*i)),y=std::bit_cast<float>(f.r.get(4*i+4));
        if(!(x>=0&&x<=1&&y>=0&&y<=1)||(!a.empty()&&x-a.back().x<1e-8))return;
        a.push_back({x,y});
    }
    if(a.front().x!=0||a.front().y!=0||a.back().x!=1||a.back().y!=1)return;
    for(unsigned i=1;i+1<a.size();++i){
        auto& b=a[i];auto& prev=a[i-1];auto& next=a[i+1];
        double h=b.x-prev.x,k=next.x-b.x,p=2*(h+k)-h*prev.m;
        b.m=k/p;
        b.v=(6*((next.y-b.y)/k-(b.y-prev.y)/h)-h*prev.v)/p;
    }
    for(std::size_t i=a.size()-1;i>0;--i)a[i-1].v-=a[i-1].m*a[i].v;
    auto& curve=s.profile.tone;
    curve.resize(16385);
    for(unsigned i=0,j=1;i<=16384;++i){
        double x=i/16384.;
        while(x>a[j].x)++j;
        auto& l=a[j-1];auto& h=a[j];
        double w=h.x-l.x,b=(x-l.x)/w,c=1-b;
        curve[i]=float(std::clamp(c*l.y+b*h.y+w*w*((c*c*c-c)*l.v+(b*b*b-b)*h.v)/6,0.,1.));
    }
}

// GoPro GPR, SMPTE ST 2073-1 elementary stream, Part 3 Bayer image.
// Directory tags are big endian even when the containing DNG is little endian.
namespace vc5 {
struct Band { B bytes; unsigned quantizer{}; };
using Plane=std::vector<int>;
struct VLC {
    struct Node { unsigned child[2]{}; int symbol{}; };
    std::array<Node,540> tree{};
    std::array<unsigned,1024> quick{};
    VLC(){
        // ST 2073-1 Tables C.1/C.2. A negative symbol represents a zero run.
        static constexpr struct {unsigned code,length;int symbol;} words[]{
            {0x0,1,-1},{0x1bb5,13,35},{0x2,2,1},{0x188b,13,30},{0x7,3,2},
            {0x18bb,13,31},{0x19,5,3},{0x18bf,13,-180},{0x30,6,4},{0x1aa8,13,32},
            {0x36,6,5},{0x1ba0,13,33},{0x6f,7,8},{0x1ba5,13,-320},{0x63,7,6},
            {0x1ba4,13,34},{0x69,7,-12},{0x3115,14,36},{0x6b,7,7},{0x3175,14,37},
            {0xd1,8,-20},{0x317d,14,38},{0xd4,8,9},{0x3553,14,39},{0xdc,8,10},
            {0x3768,14,40},{0x189,9,11},{0x6e87,15,46},{0x18a,9,-32},{0x6ed3,15,47},
            {0x1a0,9,12},{0x62e8,15,42},{0x1ab,9,13},{0x62f8,15,43},{0x377,10,18},
            {0x6228,15,41},{0x310,10,14},{0x6aa4,15,44},{0x316,10,15},{0x6e85,15,45},
            {0x343,10,-60},{0xc453,16,48},{0x354,10,16},{0xc5d3,16,49},{0x375,10,17},
            {0xc5f3,16,50},{0x623,11,19},{0xdda4,16,53},{0x684,11,20},{0xdd08,16,51},
            {0x685,11,-100},{0xdd0c,16,52},{0x6ab,11,21},{0x1bb4b,17,61},{0x6ec,11,22},
            {0x1bb4a,17,60},{0xddb,12,29},{0x18ba5,17,55},{0xc5c,12,24},{0x18be5,17,56},
            {0xc5e,12,25},{0x1aa95,17,57},{0xc44,12,23},{0x1aa97,17,58},{0xd55,12,26},
            {0x188a4,17,54},{0xdd1,12,27},{0x1ba13,17,59},{0xdd3,12,28},{0x31748,18,62},
            {0x317c8,18,63},{0x3552df,22,98},{0x35528,18,64},{0x62e933,23,102},{0x3552c,18,65},
            {0x62295d,23,101},{0x37424,18,66},{0x6aa53d,23,103},{0x37434,18,67},{0x6aa53f,23,105},
            {0x37436,18,68},{0x6aa53e,23,104},{0x62294,19,69},{0x6e86b9,23,106},{0x62e92,19,70},
            {0x6e86f8,23,107},{0x62f92,19,71},{0xd54a79,24,111},{0x6aa52,19,72},{0xc5d265,24,109},
            {0x6aa5a,19,73},{0xc452b8,24,108},{0x6e86a,19,75},{0xdd0d71,24,113},{0x6e86e,19,76},
            {0xd54a78,24,110},{0x6e84a,19,74},{0xdd0d70,24,112},{0xc452a,20,77},{0xdd0df2,24,114},
            {0xc5d27,20,78},{0xdd0df3,24,115},{0xc5f26,20,79},{0x188a5f6,25,225},{0xd54a6,20,80},
            {0x188a5f5,25,189},{0xd54b6,20,81},{0x188a5f4,25,188},{0xdd096,20,82},{0x188a5f3,25,203},
            {0xdd0d6,20,83},{0x188a5f2,25,202},{0xdd0de,20,84},{0x188a5f1,25,197},{0x188a56,21,85},
            {0x188a5f0,25,207},{0x18ba4d,21,86},{0x188a5ef,25,169},{0x18be4e,21,87},{0x188a5ee,25,223},
            {0x18be4f,21,88},{0x188a5ed,25,159},{0x1aa96e,21,89},{0x188a5aa,25,235},{0x1ba12e,21,90},
            {0x188a5e3,25,152},{0x1ba12f,21,91},{0x188a5df,25,192},{0x1ba1af,21,92},{0x188a589,25,179},
            {0x1ba1bf,21,93},{0x188a5dd,25,201},{0x37435d,22,99},{0x188a578,25,172},{0x37437d,22,100},
            {0x188a5e0,25,149},{0x317498,22,94},{0x188a588,25,178},{0x35529c,22,95},{0x188a5d6,25,120},
            {0x35529d,22,96},{0x188a5db,25,219},{0x3552de,22,97},{0x188a5e1,25,150},{0x188a587,25,127},
            {0x188a57d,25,162},{0x188a59a,25,211},{0x188a5a3,25,213},{0x188a5c4,25,125},{0x188a5e8,25,165},
            {0x188a5ec,25,158},{0x188a5a2,25,212},{0x188a586,25,247},{0x188a57c,25,227},{0x188a573,25,238},
            {0x188a58e,25,198},{0x188a59c,25,163},{0x188a5b3,25,236},{0x188a5c8,25,228},{0x188a5b2,25,234},
            {0x188a5fb,25,183},{0x188a5b1,25,117},{0x188a5a1,25,217},{0x188a5b0,25,215},{0x188a5eb,25,168},
            {0x188a5af,25,124},{0x188a5a8,25,122},{0x188a5ae,25,123},{0x188a584,25,128},{0x188a5ad,25,254},
            {0x188a5d2,25,249},{0x188a5ac,25,253},{0x188a599,25,187},{0x188a5ab,25,148},{0x188a598,25,186},
            {0x188a5da,25,218},{0x188a583,25,136},{0x188a5e4,25,146},{0x18ba4c9,25,181},{0x188a5e5,25,147},
            {0x188a5d0,25,255},{0x188a5d9,25,224},{0x188a594,25,230},{0x188a5b5,25,143},{0x188a582,25,135},
            {0x188a5bc,25,184},{0x188a5cb,25,233},{0x188a5bd,25,185},{0x188a5d8,25,222},{0x188a5e9,25,166},
            {0x188a5e7,25,145},{0x188a5cc,25,132},{0x188a581,25,134},{0x188a585,25,129},{0x188a5ea,25,167},
            {0x188a5d3,25,250},{0x188a5a9,25,248},{0x188a5e2,25,151},{0x188a5a6,25,209},{0x188a595,25,119},
            {0x188a580,25,243},{0x188a596,25,193},{0x188a5a0,25,216},{0x188a5b8,25,176},{0x188a59d,25,164},
            {0x188a590,25,245},{0x188a5c3,25,140},{0x188a5c9,25,229},{0x188a57f,25,157},{0x188a5a4,25,206},
            {0x188a5c0,25,239},{0x188a5e6,25,144},{0x188a5de,25,191},{0x188a5a5,25,208},{0x188a5d4,25,251},
            {0x188a5ce,25,137},{0x188a57e,25,156},{0x188a5bf,25,241},{0x188a5c2,25,139},{0x188a572,25,237},
            {0x188a592,25,242},{0x188a59b,25,190},{0x188a5cd,25,133},{0x188a5be,25,240},{0x188a5c7,25,131},
            {0x188a5ca,25,232},{0x188a5d5,25,252},{0x188a57b,25,171},{0x188a58d,25,205},{0x188a58c,25,204},
            {0x188a58b,25,118},{0x188a58a,25,214},{0x18ba4c8,25,180},{0x188a5c5,25,126},{0x188a5fa,25,182},
            {0x188a5bb,25,175},{0x188a5c1,25,141},{0x188a5cf,25,138},{0x188a5b9,25,177},{0x188a5b6,25,153},
            {0x188a597,25,194},{0x188a5fe,25,160},{0x188a5d7,25,121},{0x188a5ba,25,174},{0x188a591,25,246},
            {0x188a5c6,25,130},{0x188a5dc,25,200},{0x188a57a,25,170},{0x188a59f,25,221},{0x188a5f9,25,196},
            {0x188a5b4,25,142},{0x188a5a7,25,210},{0x188a58f,25,199},{0x188a5fd,25,155},{0x188a5b7,25,154},
            {0x188a593,25,244},{0x188a59e,25,220},{0x188a5f8,25,195},{0x188a5ff,25,161},{0x188a5fc,25,231},
            {0x188a579,25,173},{0x188a5f7,25,226},{0x3114ba2,26,116},{0x3114ba3,26,256},
        };
        unsigned used=1;
        for(auto [word,length,symbol]:words){
            unsigned node=0;
            while(length){
                auto& next=tree[node].child[(word>>--length)&1];
                if(!next){require(used<tree.size());next=used++;}
                node=next;
            }
            tree[node].symbol=symbol;
        }
        for(unsigned i=0;i<quick.size();++i){
            unsigned node=0,n=0;
            while(n<10&&!tree[node].symbol)node=tree[node].child[(i>>(9-n++))&1];
            quick[i]=node*16+n;
        }
    }
};
Plane residual(Band band,size_t size){
    static const VLC codes;
    const auto b=band.bytes;
    require(band.quantizer && band.quantizer<=4096 && !b.empty());
    Plane v(size);
    size_t pos=0,at=0;
    auto peek=[&](){
        auto i=pos/8;
        require(i<b.size(),"GPR entropy length");
        unsigned bits=0;
        if(i+4<=b.size()){
            bits=(unsigned(b[i])<<24)|(unsigned(b[i+1])<<16)|(unsigned(b[i+2])<<8)|b[i+3];
        }else for(unsigned j=0;i+j<b.size();++j)bits|=unsigned(b[i+j])<<(24-8*j);
        return bits<<(pos&7);
    };
    for(;;){
        unsigned entry=codes.quick[peek()>>22];
        unsigned node=entry/16;
        pos+=entry%16;
        while(!codes.tree[node].symbol){
            node=codes.tree[node].child[peek()>>31];
            ++pos;
            require(node!=0);
        }
        int symbol=codes.tree[node].symbol;
        if(symbol==256)break;
        if(symbol<0){
            require(size_t(-symbol)<=size-at,"GPR zero run");
            at+=size_t(-symbol);
        }else{
            require(at<size,"GPR coefficient count");
            auto a=unsigned(symbol);
            int value=int((a+768ull*a*a*a/(255*255*255))*band.quantizer);
            v[at++]=(peek()>>31)?-value:value;
            ++pos;
        }
    }
    require(at==size && pos<=b.size()*8 && b.size()*8-pos<32,"GPR band terminator");
    while(pos<b.size()*8){require((peek()>>31)==0);++pos;}
    return v;
}
// Annex A. Synthesize a pair from a three-tap neighbourhood. The two
// edge filters extrapolate from the available side, including odd crops.
template<class Emit> void synthesis(const int* low,const int* high,unsigned n,unsigned stride,Emit emit){
    require(n>=3);
    auto pair=[&](unsigned i,int even,int odd){
        int h=high[i*stride];
        emit(i,(((even+4)>>3)+h)>>1,(((odd+4)>>3)-h)>>1);
    };
    int a=low[0],b=low[stride],c=low[2*stride];
    pair(0,11*a-4*b+c,5*a+4*b-c);
    for(unsigned i=1;i+1<n;++i){
        a=low[(i-1)*stride];b=low[i*stride];c=low[(i+1)*stride];
        pair(i,8*b+a-c,8*b+c-a);
    }
    pair(n-1,5*c+4*b-a,11*c-4*b+a);
}
Plane expand(const Plane &low,const Band *bands,unsigned width,unsigned height,unsigned shift){
    unsigned w=(width+1)/2,h=(height+1)/2;
    size_t n=size_t(w)*h;
    require(low.size()==n);
    Plane lh=residual(bands[0],n),hl=residual(bands[1],n),hh=residual(bands[2],n);
    Plane v(w*height),d(w*height),out(width*height);
    auto vertical=[&](Plane &to,const Plane &a,const Plane &b){
        for(unsigned x=0;x<w;++x)synthesis(a.data()+x,b.data()+x,h,w,[&](unsigned i,int even,int odd){
            to[2*i*w+x]=even;
            if(2*i+1<height)to[(2*i+1)*w+x]=odd;
        });
    };
    vertical(v,low,hl);vertical(d,lh,hh);
    for(unsigned y=0;y<height;++y)
        synthesis(v.data()+y*w,d.data()+y*w,w,1,[&](unsigned i,int even,int odd){
            out[y*width+2*i]=std::clamp(even*(1<<shift),-32768,65535);
            if(2*i+1<width)out[y*width+2*i+1]=std::clamp(odd*(1<<shift),-32768,65535);
        });
    return out;
}
// On a seekable GPR, parse every VC-5 tag and verify all forty band
// extents. Read only the levels used by this exact reconstruction scale.
// Materialize the selected bands before parallel synthesis.
void unpack(raw::Sensor& s,TiffInput stream,unsigned edge=0,U start=0,U length=0){
    if(!length)length=stream.length;
    require(start<=stream.length&&length<=stream.length-start);
    unsigned scale=1;
    if(edge)while(scale<8 && std::max(s.width,s.height)>=4ull*edge*scale)scale*=2;
    const unsigned needed=scale==8?1:scale==4?4:scale==2?7:10;
    std::array<std::uint8_t,512> window;
    U origin=0,available=0;
    auto tag=[&](U pos){
        require(pos<=length&&length-pos>=4);
        if(!stream.memory.empty())return Reader{stream.memory,false}.get(start+pos);
        if(pos<origin||pos+4>origin+available){
            origin=pos;
            available=std::min<U>(window.size(),length-pos);
            stream.read(stream.context,start+pos,std::span(window).first(available));
        }
        return Reader{window,false}.get(pos-origin);
    };
    require(tag(0)==0x56432d35 && s.width%2==0 && s.height%2==0 && s.width>=64 && s.height>=64);
    Band channels[4][10]{};
    std::vector<std::vector<std::uint8_t>> dataBlocks;
    unsigned channel=0,band=0,q=0,count=0,seen=0,present[4]{};
    for(U p=4;p<length;){
        require(++count<=4096);
        auto pair=tag(p);
        auto t=pair>>16,value=pair&65535;p+=4;
        bool optional=t>=32768;
        if(optional)t=65536-t;
        if(t>=8192){
            auto words=value+((t<16384||(t>>8)==0x60)?(t&255)*65536:0);
            require(words<=(length-p)/4);
            // Section headers contain nested tags, not a second payload.
            if(t>=0x2000&&t<0x2500)continue;
            if((t>>8)==0x60){
                auto& mask=present[channel];
                require(!(mask&(1u<<band))&&words);
                mask|=1u<<band;
                if(band<needed){
                    auto& dest=channels[channel][band];
                    const auto bytes=4u*words;
                    if(stream.memory.empty()){
                        auto& block=dataBlocks.emplace_back(bytes);
                        stream.read(stream.context,start+p,block);
                        dest={block,q};
                    }else dest={stream.memory.subspan(start+p,bytes),q};
                }
            }else require(optional);
            p+=4ull*words;
            continue;
        }
        switch(t){
        case 12: require(value==4);seen|=1;break;
        case 20: require(value==s.width);seen|=2;break;
        case 21: require(value==s.height);seen|=4;break;
        case 84: require(value==4);seen|=8;break;
        case 106:case 107: require(value==2);break;
        case 108: require(value==1);break;
        case 102: require(value==12);seen|=16;break;
        case 109: require(value==0x2800);seen|=32;break;
        case 35: require(value==16);break;
        case 62: require(value<4);channel=value;break;
        case 48: require(value<10);band=value;break;
        case 53: q=value;break;
        default:require(optional);
        }
    }
    require(seen==63);
    for(unsigned mask:present)require(mask==1023);
    unsigned w=s.width/2,h=s.height/2;
    unsigned cols=(w+scale-1)/scale,rows=(h+scale-1)/scale;
    std::array<Plane,4> decoded;
    raw::rows(4,cols*rows,[&](unsigned first,unsigned last){
        for(unsigned c=first;c<last;++c){
            auto bands=channels[c];
            auto& data=decoded[c];
            auto size=((w+7)/8)*((h+7)/8);
            data.resize(size);
            auto low=bands[0].bytes;
            require(low.size()==((2*size+3)&~3u));
            for(unsigned j=0;j<size;++j)data[j]=(low[2*j]<<8)|low[2*j+1];
            for(unsigned level=4,offset=1;level>=scale;level/=2,offset+=3)
                data=expand(data,bands+offset,(w+level-1)/level,(h+level-1)/level,level==1?0:2);
        }
    });
    if(scale>1){
        s.width=s.w=s.right=cols*2;s.height=s.h=s.bottom=rows*2;
        s.left=s.top=s.x=s.y=0;
    }
    s.samples.resize(size_t(s.width)*s.height);
    // GPR maps its logarithmic twelve-bit components to 14-bit linear light.
    static const auto linear=[]{
        std::array<uint16_t,4096> lut{};
        for(unsigned i=0;i<lut.size();++i)
            lut[i]=uint16_t(std::lround(16383.*(std::pow(113.,i/4095.)-1.)/112.));
        return lut;
    }();
    auto sample=[&](int v){return linear[std::clamp(v,0,4095)];};
    for(unsigned y=0;y<rows;++y)for(unsigned x=0;x<cols;++x){
        unsigned j=y*cols+x;
        int g=decoded[0][j],rg=decoded[1][j],bg=decoded[2][j],diff=decoded[3][j];
        // All intermediate lowpass outputs retain the first level's 4x gain.
        if(scale>1){g>>=2;rg>>=2;bg>>=2;diff>>=2;}
        auto out=s.samples.data()+2*(y*s.width+x);
        out[0]=sample(g+2*(rg-2048));out[1]=sample(g+diff-2048);
        out[s.width]=sample(g-diff+2048);out[s.width+1]=sample(g+2*(bg-2048));
    }
}
} // namespace vc5

struct Layout {
    Reader file;
    Ifd raw;
    raw::Sensor s;
    DngInfo info{};
    std::array<B,4> shift{};
    unsigned tw=0,th=0,nx=0,ny=0,predictor=1;
    bool tiled=false,legacy=false,floating=false,sigma=false,separate=false,m11=false,drone=false;
    unsigned segments()const{return nx*ny*(separate?3:1);}
    unsigned channels()const{return separate?1:s.channels;}
    // Some linear mobile captures declare 16-bit storage but each
    // independent SOF3 frame codes 12 or 14 significant bits.
    unsigned precision(B frame)const{
        if(s.depth==16&&frame.size()>=10&&frame[0]==0xc3&&(frame[3]==12||frame[3]==14)&&
           std::all_of(s.white.begin(),s.white.begin()+s.channels,
                       [&](double v){return v<(1u<<frame[3]);}))return frame[3];
        return s.depth;
    }
    std::pair<unsigned,unsigned> extent(unsigned i,U length)const{
        auto offset=raw.field(tiled?324:273).number(i);
        auto size=raw.field(tiled?325:279).number(i);
        require(offset>=8&&size);
        // L2D-20c counts only the active pixels, but stores complete rows.
        // Accept this discrepancy only on a single, final, sector-aligned strip.
        if(!tiled&&ny==1&&info.compression==1&&s.bayer&&s.depth==16&&
           s.width==5376&&s.height==3956&&s.left==0&&s.right==5280&&
           size==s.right*s.height*2&&offset%512==0&&length==offset+U(s.width)*s.height*2)
            size=s.width*s.height*2;
        require(offset<=length&&size<=length-offset,"DNG range");
        return {offset,size};
    }
    B block(unsigned i)const{
        auto [offset,size]=extent(i,file.data.size());
        return file.data.subspan(offset,size);
    }
    void preview(const Ifd& d,IndexReads* index){
        if(!(d.one(254)&1)||d.one(259)!=7||!d.has(273)||!d.has(279)||
           d.field(273).n!=1||d.field(279).n!=1)return;
        unsigned w=d.one(256),h=d.one(257);
        if(!w||!h||U(w)*h>16*Mi||U(w)*h<=U(info.preview_width)*info.preview_height)return;
        const auto orientation=d.one(274,s.orientation);
        if(!orientation||orientation>8)return;
        const auto at=d.one(273),length=d.one(279);
        if(length<4)return;
        if(index){
            require(at>=8&&at<=index->source.length&&length<=index->source.length-at);
            auto lead=index->read(file.data,at,2);
            if(lead[0]!=255||lead[1]!=216)return;
            index->offset=at;index->size=length;
        }else{
            auto bytes=file.slice(at,length);
            if(bytes[0]!=255||bytes[1]!=216)return;
            info.preview=bytes;
        }
        info.preview_width=w;info.preview_height=h;
        info.preview_orientation=orientation;
    }
    explicit Layout(B b,IndexReads* index=nullptr,bool develop=false):file{b,!b.empty()&&b[0]=='I'}{
        const U length=index?index->source.length:b.size();
        require(length<=256*Mi&&(index||has_dng_signature(b)));
        unsigned root=file.get(4);
        auto main=directory(file,root,info.entries,false,0,index);
        auto& version=main.field(50706);
        // Some DJI writers append a single NUL to both version byte arrays.
        require(version.type==1&&(version.n==4||(version.n==5&&!version.number(4)))&&version.number()==1);
        legacy=version.number(1)<1;
        if(main.has(50707)){
            auto& v=main.field(50707);
            require(v.type==1&&(v.n==4||(v.n==5&&!v.number(4)))&&v.number()==1&&v.number(1)<=7);
        }
        std::string_view name;
        if(main.has(50708)){
            auto bytes=main.field(50708).r.data;
            name={reinterpret_cast<const char*>(bytes.data()),bytes.size()};
            name=name.substr(0,name.find(char(0)));
        }
        drone=name.starts_with("Hasselblad L2D-20c")||name.starts_with("DJI ");
        const bool pentax=name=="PENTAX K-70"||name=="PENTAX K-1"||name=="PENTAX K-1 Mark II";
        std::vector<Ifd> dirs{main};
        std::vector<unsigned> offsets{root};
        for(unsigned i=0;i<dirs.size();++i){
            auto push=[&](unsigned p){
                require(p&&offsets.size()<32&&std::find(offsets.begin(),offsets.end(),p)==offsets.end(),"DNG directory chain");
                offsets.push_back(p);
            };
            auto& d=dirs[i];
            // A SonyIMX phone writer points the chain into a pair of
            // ColorMatrix denominators. Keep cycle checks on real IFDs.
            if(d.next&&!(i==0&&name=="SonyIMX"&&d.next==746&&file.get(d.next)==0x7fffffff&&
                         file.get(U(d.next)+4)==0x7fffffff))push(d.next);
            if(d.has(330)){
                auto& sub=d.field(330);require(sub.n<=31);
                if(!(i==0&&name=="X8SE"&&!d.one(254)&&sub.n==1&&!sub.number()))
                    for(unsigned k=0;k<sub.n;++k)push(sub.number(k));
            }
            while(dirs.size()<offsets.size())dirs.push_back(directory(file,offsets[dirs.size()],info.entries,pentax,0,index));
        }
        std::vector<const Ifd*> masters;
        for(auto& d:dirs){
            auto photo=d.one(262);
            if(d.one(254)==0&&(photo==32803||photo==34892))masters.push_back(&d);
        }
        require(!masters.empty(),"Missing DNG master");
        raw=*masters.front();
        if(masters.size()!=1){
            require(!index&&pentax&&masters.size()==4&&dirs.size()==9,"Ambiguous DNG master");
            // Four matching Bayer strips, each with its own independent
            // lossless JPEG predictor. Refuse aliases and mixed layouts.
            U end=8;
            for(unsigned i=0;i<4;++i){
                const auto& d=*masters[i];
                require(d.fields.size()==raw.fields.size()&&d.one(259)==7&&d.one(262)==32803&&
                        d.one(258)==14&&d.one(278)==d.one(257)&&!d.has(324));
                for(const auto& [tag,value]:raw.fields){
                    if(tag==273||tag==279)continue;
                    const auto& other=d.field(tag,value.n);
                    require(value.type==other.type&&std::ranges::equal(value.r.data,other.r.data));
                }
                U start=d.one(273),size=d.one(279);
                require(start>=end&&size>4);
                shift[i]=file.slice(start,size);end=start+size;
            }
        }
        s.orientation=raw.one(274,main.one(274,1));
        if(s.orientation==9&&name=="Nexus 5X-LGE-google")s.orientation=1;
        require(s.orientation>=1&&s.orientation<=8);
        separate=raw.one(284,1)==2;
        if(separate)require(raw.one(262)==34892&&raw.one(277)==3);
        sensor(raw,s,separate);camera(main,s.camera);
        if(develop){
            try{mobileProfile(raw,main,s);}
            catch(const std::runtime_error&){s.profile={};} // optional profile only
        }
        s.directional=s.bayer&&s.camera.matrix&&s.depth>=12;
        s.balance_edges=s.directional;
        if(!shift[0].empty()){
            require(!s.xtrans&&U(s.width)*s.height<=40*Mi && s.linear.empty() && s.delta_h.empty()&&s.delta_v.empty()&&
                    !s.spatial()&&!s.rgb_gain.width&&!s.warp&&!s.fix_constant&&s.bad_sites.empty()&&
                    !raw.has(51008)&&!raw.has(51009)&&!raw.has(51022));
        }
        info.width=s.width;info.height=s.height;info.crop_width=s.w;info.crop_height=s.h;
        info.channels=s.channels;info.orientation=s.orientation;info.depth=s.depth;info.bayer=s.bayer;
        info.compression=raw.one(259,1);predictor=raw.one(317,1);
        m11=name=="LEICA M11";
        sigma=name=="SIGMA fp"||name=="SIGMA fp L";
        floating=raw.has(339)&&raw.field(339,s.channels).number()==3;
        if(floating){
            require(U(s.width)*s.height*s.channels<=64*Mi&&shift[0].empty()&&!s.xtrans&&s.linear.empty()&&!s.fix_constant&&s.bad_sites.empty()&&
                    s.sample_maps.empty()&&
                    ((predictor==1&&info.compression==1)||
                     ((predictor==1||predictor==3||predictor==34894||predictor==34895)&&
                      (info.compression==8||info.compression==32946))));
        }
        switch(info.compression){
        case 1:case 5:case 7:case 8:case 32946:case 32773:break;
        case 9:{
            const auto model=main.field(50708).r.data;
            require(model.size()>=7 && std::equal(model.begin(),model.begin()+6,"GoPro ") &&
                    s.depth==16 && s.bayer && s.pattern==std::array<unsigned,4>{0,1,1,2} &&
                    (U(s.width)*s.height<=24*Mi||(s.width==5568&&s.height==4872)) &&
                    !s.warp && !s.spatial() &&
                    !s.rgb_gain.width && s.sample_maps.empty() && s.linear.empty() && s.delta_h.empty() && s.delta_v.empty());
            break;
        }
        case 52546:
            // Each strip or tile has a complete, independent codestream.
            // Validate the segment and padded image budgets after reading the grid.
            require(predictor==1);
            break;
        case 34892:require(!separate&&s.channels==3&&s.depth==8);break;
        default:require(false,"Unsupported DNG compression");
        }
        require(floating||predictor==1||(predictor==2&&(s.depth==8||s.depth==16)&&
            (info.compression==5||info.compression==8||info.compression==32946)));
        tiled=raw.has(324);
        require(tiled!=raw.has(273)&&tiled==raw.has(325)&&tiled!=raw.has(279));
        tw=tiled?raw.one(322):s.width;th=tiled?raw.one(323):std::min(s.height,raw.one(278,s.height));
        require(tw&&th&&tw<=65536&&th<=65536);
        nx=(s.width+tw-1)/tw;ny=(s.height+th-1)/th;
        if(info.compression==9)require(tiled && tw==s.width && th==s.height);
        bool singleRgb=!separate&&!tiled&&ny==1&&s.channels==3&&info.compression==7;
        require(U(nx)*ny<=(separate?65536/3:65536)&&U(tw)*th*channels()<=(singleRgb?150:96)*Mi);
        info.reduced_dng=singleRgb&&s.width%4==0&&s.height%4==0&&s.width==s.w&&s.height==s.h&&
            s.linear.empty()&&s.sample_maps.empty()&&s.delta_h.empty()&&s.delta_v.empty()&&s.curves[0].empty()&&
            s.curves[1].empty()&&s.curves[2].empty()&&!s.warp&&!s.spatial()&&!s.rgb_gain.width&&
            std::all_of(s.black.begin(),s.black.end(),[](double x){return x==0;});
        info.work_pixels=tiled?U(nx)*ny*tw*th:U(s.width)*s.height;
        if(info.compression==52546){
            require(U(tw)*th<=16*Mi&&U(nx)*ny<=4096&&info.work_pixels*s.channels<=150*Mi,
                    "DNG JPEG XL tile budget");
        }else{
            const bool linearTiles=s.channels==3&&info.compression==7&&U(tw)*th<=2*Mi;
            require(info.work_pixels*s.channels<=((singleRgb||linearTiles)?150:128)*Mi);
        }
        raw.field(tiled?324:273,segments());raw.field(tiled?325:279,segments());
        U total=0;
        std::vector<std::pair<U,U>> extents;
        for(unsigned i=0;i<segments();++i){
            const auto [at,size]=extent(i,length);
            total+=size;
            if(separate)extents.emplace_back(at,U(at)+size);
        }
        require(total<=length,"Repeated DNG data");
        std::sort(extents.begin(),extents.end());
        for(unsigned i=1;i<extents.size();++i)require(extents[i-1].second<=extents[i].first);
        // Single-strip linear RGB phones can have a JPEG with nonstandard
        // entropy fill. The full-input path already tries it before the
        // lossless sensor. Avoid transferring that same strip twice.
        if(index&&singleRgb)return;
        for(auto& d:dirs){
            try{preview(d,index);}catch(const std::runtime_error&){/* Optional JPEG only. */}
        }
    }
    void read(unsigned i){
        // PlanarConfiguration 2 numbers the tiles of each component
        // consecutively. Predictor state ends at the segment boundary.
        const unsigned plane=i/(nx*ny);
        unsigned x0=(i%nx)*tw,y0=((i/nx)%ny)*th;
        unsigned rows=tiled?th:std::min(th,s.height-y0);
        const unsigned stride=tw*channels();
        const unsigned used=std::min(s.width-x0,tw)*channels();
        const unsigned row=(stride*s.depth+7)/8;
        U size=U(row)*rows;
        B bytes=block(i);
        std::vector<std::uint8_t> buffer;
        std::vector<std::uint16_t> jpeg;
        Image lossy;
        switch(info.compression){
        case 52546:
            jpeg=jxl_sensor(bytes,tw,rows,channels(),s.depth);
            break;
        case 7:{
            unsigned w=stride,h=rows;
            const auto frame=jpegFrame(bytes);
            const auto bits=precision(frame);
            if(s.bayer&&frame.size()>=10&&frame[0]==0xc3){
                // Blackmagic groups adjacent sensor rows into a single scanline.
                if(rows%2==0&&unsigned(frame[4])*256+frame[5]==rows/2){
                    w*=2;h/=2;
                }
            }
            // DJI files can store two adjacent rows per SOF3 scanline
            // and round each tile independently to the next sector. The
            // padding can contain FF D9, so never search it for a marker.
            unsigned padding=0;
            if(tiled&&s.bayer&&s.depth==16&&bytes.size()%512==0&&
               bytes.size()>4096&&bytes[2]==255&&bytes[3]==195){
                if(nx==1&&ny==1)padding=4093;
                else if(drone&&frame.size()>=10&&frame[8]==1&&h*2==rows)
                    padding=511;
            }
            // M11 counts reserved space after the entropy stream in its
            // sector-aligned strip. The SOF3 reader must still consume all
            // samples and encounter the EOI exactly at the trimmed end.
            if(m11&&!tiled&&ny==1&&s.bayer&&s.depth==16&&bits==14&&frame[8]==2&&
               bytes.size()>1024&&bytes.size()%512==0){
                for(auto end=bytes.size()-1023;end<bytes.size();++end){
                    if(bytes[end-1]==255&&bytes[end]==217){bytes=bytes.first(end+1);break;}
                }
            }
            // The fp and fp L may include zero fill in the tile count.
            // Stop only at a real EOI after at most one KiB of padding.
            if(sigma&&tiled&&tw==256&&th==256&&s.depth==14&&s.bayer&&
               frame.size()>=10&&frame[0]==0xc3&&frame[8]==2){
                auto end=bytes.size();
                while(end>2&&bytes.size()-end<1024&&!bytes[end-1])--end;
                if(bytes[end-2]==255&&bytes[end-1]==217)bytes=bytes.first(end);
            }
            // Extended sequential 12-bit CinemaDNG packs each pair of
            // Bayer rows into a single JPEG row. Do not quantize to BGRA.
            if(s.bayer&&tiled&&s.depth==12&&s.linear.size()==4096&&!frame.empty()&&frame[0]==0xc1){
                require(rows%2==0);
                jpeg=decode_jpeg_sensor(bytes,tw*2,rows/2);
            }else jpeg=raw::lossless_jpeg(bytes,w,h,bits,legacy,0,false,0,false,false,false,{.padding=padding});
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
            // Sigma fp appends a fixed trailer to packed strips.
            if(!tiled&&ny==1&&s.bayer&&((s.depth==8&&s.linear.size()==256&&bytes.size()==size+8)||
               (((sigma&&s.depth==10)||(s.depth==12&&s.warp&&s.rgb_gain.width))&&bytes.size()==size+12)))
                bytes=bytes.first(static_cast<std::size_t>(size));
            require(bytes.size()==size,"DNG uncompressed byte count");
        }
        if(predictor==2)undo_tiff_predictor2(buffer,row,s.depth,channels(),file.le);
        if(!buffer.empty())bytes=buffer;
        if(floating){
            require(bytes.size()==size);
            const unsigned planes=s.depth/8;
            const unsigned step=channels()*(predictor==3?1:predictor==34894?2:4);
            for(unsigned y=0;y<rows&&y+y0<s.height;++y){
                const auto offset=std::size_t(y)*row;
                auto p=bytes.data()+offset;
                // Planar strips have one history each. In interleaved
                // strips each component predicts the same component.
                auto dst=s.floating.data()+(std::size_t(y+y0)*s.width+x0)*s.channels;
                auto store=[&](unsigned x,unsigned bits){
                    dst[separate?3*x+plane:x]=sensor_float(bits,s.depth);
                };
                if(predictor!=1){
                    // Delta history spans the MSB-first byte planes of
                    // one padded tile row and resets at the next row.
                    auto r=buffer.data()+offset;
                    for(unsigned j=step;j<row;++j)r[j]=std::uint8_t(r[j]+r[j-step]);
                    for(unsigned x=0;x<used;++x){
                        unsigned bits=0;
                        for(unsigned k=0;k<planes;++k)bits=(bits<<8)|p[x+k*stride];
                        store(x,bits);
                    }
                }else for(unsigned x=0;x<used;++x,p+=planes){
                    unsigned bits=0;
                    for(unsigned k=0;k<planes;++k)bits=(bits<<8)|p[file.le?planes-1-k:k];
                    store(x,bits);
                }
            }
            return;
        }
        for(unsigned y=0;y<rows&&y+y0<s.height;++y){
            auto dst=s.samples.data()+(std::size_t(y+y0)*s.width+x0)*s.channels;
            if(!jpeg.empty()){
                const auto* src=jpeg.data()+std::size_t(y)*stride;
                if(separate)for(unsigned x=0;x<used;++x)dst[3*x+plane]=src[x];
                else std::copy_n(src,used,dst);
                continue;
            }
            if(!lossy.pixels.empty()){
                auto p=lossy.pixels.data()+std::size_t(y)*tw*4;
                for(unsigned x=0;x<used;x+=3,p+=4){dst[x]=p[2];dst[x+1]=p[1];dst[x+2]=p[0];}
                continue;
            }
            auto p=bytes.data()+std::size_t(y)*row;
            if(separate){
                unsigned cache=0,left=0;
                for(unsigned x=0;x<used;++x){
                    while(left<s.depth){cache=cache*256+*p++;left+=8;}
                    left-=s.depth;
                    auto value=std::uint16_t((cache>>left)&((1u<<s.depth)-1));
                    dst[3*x+plane]=s.depth==16&&file.le?std::byteswap(value):value;
                }
            }else if(s.depth==16){
                if(file.le==(std::endian::native==std::endian::little))
                    std::memcpy(dst,p,2ull*used);
                else for(unsigned x=0;x<used;++x,p+=2)dst[x]=std::uint16_t(file.le?p[0]+256*p[1]:p[1]+256*p[0]);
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
DngPreview dng_preview_index(TiffInput source,B prefix){
    require(source.read&&prefix.size()>=8&&prefix.size()<=source.length&&
            (prefix[0]=='M'||prefix[0]=='I')&&prefix[1]==prefix[0]&&Reader{prefix,prefix[0]=='I'}.get(2,2)==42);
    IndexReads index{source,{}};
    Layout layout(prefix,&index);
    return {layout.info,index.offset,index.size};
}
Image gpr_stream_thumbnail(TiffInput source,B prefix,unsigned edge){
    require(source.read&&edge&&edge<=1024&&prefix.size()>=8&&prefix.size()<=source.length&&has_dng_signature(prefix));
    IndexReads index{source,{}};
    Layout layout(prefix,&index);
    require(layout.info.compression==9&&layout.segments()==1);
    auto [at,size]=layout.extent(0,source.length);
    vc5::unpack(layout.s,source,edge,at,size);
    return raw::render_dng_thumbnail(layout.s,edge);
}
static raw::Sensor unpackLayout(Layout& layout){
    auto& s=layout.s;
    if(!layout.shift[0].empty()){
        std::array<std::vector<std::uint16_t>,4> frames;
        raw::rows(4,s.width*s.height,[&](unsigned first,unsigned last){
            for(unsigned i=first;i<last;++i)
                frames[i]=raw::lossless_jpeg(layout.shift[i],s.width,s.height,s.depth);
        });
        raw::combine_pentax(s,frames);
    }else if(!layout.separate&&layout.info.compression==52546&&layout.tw==s.width&&layout.th==s.height){
        s.samples=jxl_sensor(layout.block(0),s.width,s.height,s.channels,s.depth);
    }else if(layout.info.compression==9){
        vc5::unpack(s,layout.block(0));
    }else if(!layout.separate&&!layout.tiled&&layout.ny==1&&s.channels==3&&layout.info.compression==7&&
       layout.info.work_pixels*3>64*Mi){
        s.samples=raw::lossless_jpeg(layout.block(0),s.width*3,s.height,layout.precision(jpegFrame(layout.block(0))),layout.legacy,3);
    }else{
        if(layout.floating)s.floating.resize(std::size_t(s.width)*s.height*s.channels);
        else s.samples.resize(std::size_t(s.width)*s.height*s.channels);
        // Each mobile DNG strip/tile owns its entropy and predictor state
        // and writes a disjoint rectangle. Bound temporary storage per worker.
        const auto n=layout.segments();
        const U words=U(layout.tw)*layout.th*layout.channels();
        if(n>=2&&words<=2*Mi&&(layout.info.compression==52546||layout.info.compression==7||layout.info.compression==8||
                              layout.info.compression==32946||layout.info.compression==1)){
            raw::rows(n,unsigned(words),[&](unsigned first,unsigned last){
                for(unsigned i=first;i<last;++i)layout.read(i);
            });
        }else for(unsigned i=0;i<n;++i)layout.read(i);
    }
    auto map_samples=[&](unsigned begin,unsigned end){
        for(unsigned i=begin;i<end;++i){
            const auto& m=s.sample_maps[i];
            const auto last=unsigned(m.values.size()-1);
            for(unsigned y=m.top;y<m.bottom;y+=m.rows){
                auto* line=s.samples.data()+std::size_t(y)*s.width*s.channels;
                for(unsigned x=m.left;x<m.right;x+=m.cols)
                    for(unsigned c=m.plane;c<m.plane+m.planes;++c){
                        auto& v=line[x*s.channels+c];
                        v=m.values[std::min(unsigned(v),last)];
                    }
            }
        }
    };
    map_samples(0,s.before_repair);
    if(s.fix_constant&&s.xtrans){
        // Collect the complete mask first. A replacement is never an input
        // to another replacement, even across a row or phase boundary.
        for(unsigned y=s.top;y<s.bottom;++y)for(unsigned x=s.left;x<s.right;++x){
            const auto i=y*s.width+x;
            if(s.samples[i]==s.bad_sample){
                require(s.bad_sites.size()<65536);
                s.bad_sites.push_back(i);
            }
        }
    }
    for(unsigned i:s.bad_sites){
        const unsigned x=i%s.width,y=i/s.width;
        if(x<s.left||x>=s.right||y<s.top||y>=s.bottom)continue;
        auto colour=[&](unsigned u,unsigned v){
            return s.mosaic6[((v-s.top)%6)*6+(u-s.left)%6];
        };
        struct Sample{unsigned value=0,distance=0;};
        auto find=[&](int dx,int dy){
            const unsigned step=s.bayer&&!s.xtrans?2:1;
            for(unsigned k=step;k<=32;k+=step){
                const unsigned u=x+k*dx,v=y+k*dy;
                if(u<s.left||u>=s.right||v<s.top||v>=s.bottom)break;
                if(s.xtrans&&colour(u,v)!=colour(x,y))continue;
                const unsigned j=v*s.width+u;
                if(!std::binary_search(s.bad_sites.begin(),s.bad_sites.end(),j))
                    return Sample{s.samples[j],k};
            }
            return Sample{};
        };
        // Prefer the smoother bracketing pair. Weight asymmetric brackets
        // by distance so a linear ramp survives a missing row or column.
        double sum=0,weights=0;
        auto pair=[&](Sample a,Sample b){
            if(!a.distance||!b.distance)return;
            const double span=a.distance+b.distance;
            const double w=1/(span+std::abs(double(a.value)-b.value));
            sum+=w*(a.value*b.distance+b.value*a.distance)/span;
            weights+=w;
        };
        auto l=find(-1,0),r=find(1,0),u=find(0,-1),v=find(0,1);
        pair(l,r);pair(u,v);
        if(!weights&&s.xtrans){
            pair(find(-1,-1),find(1,1));pair(find(-1,1),find(1,-1));
        }
        if(!weights)for(auto p:{l,r,u,v})if(p.distance){
            sum+=double(p.value)/p.distance;weights+=1./p.distance;
        }
        if(weights)s.samples[i]=std::uint16_t(sum/weights+.5);
    }
    if(s.fix_constant&&!s.xtrans&&std::find(s.samples.begin(),s.samples.end(),s.bad_sample)!=s.samples.end()){
        // Only measured neighbours of the same CFA colour contribute. Keep
        // repaired sites out of subsequent estimates in a defect cluster.
        // In a monochrome plane the adjacent site measures the same band.
        const unsigned step=s.bayer?2:1;
        constexpr unsigned radius=32;
        const unsigned rows=std::min(radius+1,s.bottom-s.top);
        std::vector<std::uint16_t> ring(rows*s.width);
        auto row=[&](unsigned y){return ring.data()+(y%rows)*s.width;};
        for(unsigned y=s.top;y<s.bottom;++y){
            auto dst=s.samples.data()+y*s.width;
            std::copy_n(dst,s.width,row(y));
            for(unsigned x=s.left;x<s.right;++x){
                if(dst[x]!=s.bad_sample)continue;
                unsigned total=0,count=0;
                auto add=[&](unsigned v){if(v!=s.bad_sample){total+=v;++count;}};
                // Keep the original isolated-site mean. Extend only when
                // all immediate neighbours belong to the same defect.
                for(unsigned k=step;k<=radius&&!count;k+=step){
                    if(x>=s.left+k)add(row(y)[x-k]);
                    if(x+k<s.right)add(dst[x+k]);
                    if(y>=s.top+k)add(row(y-k)[x]);
                    if(y+k<s.bottom)add(dst[x+k*s.width]);
                }
                if(count)dst[x]=std::uint16_t((total+count/2)/count);
            }
        }
    }
    map_samples(s.before_repair,unsigned(s.sample_maps.size()));
    if(!s.linear.empty())for(auto& v:s.samples)v=s.linear[std::min<std::size_t>(v,s.linear.size()-1)];
    return std::move(s);
}
raw::Sensor raw::unpack_dng(B b){
    Layout layout(b,nullptr,true);
    return unpackLayout(layout);
}
Image reduced_dng(B b,unsigned edge){
    Layout layout(b,nullptr,true);
    auto &s=layout.s;
    // The shell never allocates four full exposures. If the camera
    // preview is unavailable, reduce the first native exposure only.
    layout.shift={};
    if(layout.info.compression==9){
        vc5::unpack(s,layout.block(0),edge);
        return raw::render_dng_thumbnail(s,edge);
    }
    if(!layout.info.reduced_dng||layout.info.work_pixels*3<=64*Mi)
        return raw::render_dng_thumbnail(unpackLayout(layout),edge);
    s.samples=raw::lossless_jpeg(layout.block(0),s.width*3,s.height,layout.precision(jpegFrame(layout.block(0))),layout.legacy,3,false,0,false,true);
    s.width=s.right=s.w=s.w/4;
    s.height=s.bottom=s.h=s.h/4;
    return raw::render_dng_thumbnail(s,edge);
}
// A phone or film scanner may omit previews and put the IFD after
// the sensor rows. Admit only flat, contiguous, 16-bit row strips.
// Keep all horizontal samples and read centred, phase-aligned bands.
Image strip_dng_thumbnail(TiffInput source,B header,unsigned edge,DngInfo& info){
    require(edge&&edge<=1024&&source.read&&header.size()>=8);
    Reader first{header,header[0]=='I'};
    const unsigned root=first.get(4);
    require(root>=8&&root<source.length&&source.length<=256*Mi);
    std::vector<std::uint8_t> tail;
    unsigned base=0;
    if(root>=header.size()){
        require(source.length-root<=256*1024);
        base=root-8;
        tail.resize(std::size_t(source.length-base));
        source.read(source.context,base,tail);
        header=tail;
    }
    const auto d=directory({header,first.le},root-base,info.entries,false,base);
    require(!d.next&&!d.one(254)&&d.has(50706)&&!d.has(330)&&!d.has(324)&&
            (d.one(262)==32803||d.one(262)==34892)&&d.one(259,1)==1&&
            d.one(278)==1&&d.one(317,1)==1);
    raw::Sensor s;
    sensor(d,s);camera(d,s.camera);
    s.orientation=d.one(274,1);
    require(s.depth==16&&s.orientation>=1&&s.orientation<=8&&!s.xtrans&&!s.spatial()&&
            !s.warp&&!s.rgb_gain.width&&s.linear.empty()&&!s.fix_constant&&s.bad_sites.empty()&&
            s.delta_v.empty()&&s.black_h<=2&&!(s.y%2)&&s.h>=2&&s.w>=2&&
            s.sample_maps.empty());
    if(d.has(339))require(d.field(339).number()==1);
    auto& offsets=d.field(273,s.height);
    auto& counts=d.field(279,s.height);
    const unsigned pitch=s.width*s.channels*2;
    const U start=offsets.number();
    require(start>=8&&start+U(s.height)*pitch<=(base?root:source.length));
    for(unsigned y=0;y<s.height;++y)
        require(counts.number(y)==pitch&&offsets.number(y)==start+U(y)*pitch);
    const auto extent=std::max(s.w,s.h);
    auto scale=[&](unsigned n){return std::max(1u,unsigned((U(n)*edge+extent/2)/extent));};
    const unsigned w=scale(s.w),h=scale(s.h);
    const unsigned unit=s.bayer||s.black_h==2?2:1;
    require(s.w/w>=unit&&s.h/h>=unit&&U(h)*pitch*unit<=60*Mi);
    const unsigned bands=std::min({4u,s.h/h,unsigned((60*Mi)/(U(h)*pitch)),
                                    unsigned((16*Mi)/(U(h)*s.width))})/unit*unit;
    require(bands);
    info.width=s.width;info.height=s.height;info.work_pixels=U(h)*bands*s.width;
    s.samples.resize(std::size_t(h)*bands*s.width*s.channels);
    for(unsigned j=0;j<h;++j){
        const unsigned row=((unsigned(U(2*j+1)*s.h/h)-bands)/2)/unit*unit;
        auto dest=reinterpret_cast<std::uint8_t*>(s.samples.data())+std::size_t(j)*bands*pitch;
        source.read(source.context,start+U(s.y+row)*pitch,{dest,bands*pitch});
    }
    if(first.le!=(std::endian::native==std::endian::little))
        for(auto& v:s.samples)v=std::uint16_t((v>>8)|(v<<8));
    s.height=s.h=s.bottom=h*bands;s.top=s.y=0;
    return raw::render_dng_thumbnail(s,w,h);
}
Image decode_dng(B b){return raw::render(raw::unpack_dng(b));}
}
