#include "jxl_internal.hpp"
#include <numeric>
namespace cpv {
namespace {
constexpr uint8_t magic[]={0,0,0,12,74,88,76,32,13,10,135,10};
}
bool has_jxl_signature(std::span<const uint8_t> b)noexcept{
    return (b.size()>=2&&b[0]==255&&b[1]==10)||(b.size()>=12&&std::equal(std::begin(magic),std::end(magic),b.begin()));
}
namespace jxl {
namespace {
u64 big(Bytes b,unsigned n=4){
    require(b.size()>=n,"JPEG XL box truncated");
    u64 x=0;for(unsigned i=0;i<n;++i)x=256*x+b[i];return x;
}
Bytes unpack(Bytes b,List<uint8_t>& joined){
    require(b.size()<=512ull*1024*1024&&has_jxl_signature(b),"Invalid JPEG XL signature or size");
    if(b[0]==255)return b;
    b=b.subspan(12);
    bool brand=false,complete=false;
    Bytes raw;
    unsigned next=0,count=0;
    while(!b.empty()){
        require(++count<65536&&b.size()>=8,"Invalid JPEG XL box list");
        u64 size=big(b),type=big(b.subspan(4)),head=8;
        if(size==1){size=big(b.subspan(8),8);head=16;}
        else if(!size)size=b.size();
        require(size>=head&&size<=b.size(),"JPEG XL box outside file");
        auto part=b.subspan(head,size-head);b=b.subspan(size);
        if(type==0x66747970){
            require(!brand&&count==1&&part.size()>=12&&part.size()%4==0&&big(part)==0x6a786c20&&big(part.subspan(4))==0,"Invalid JPEG XL brand");
            for(size_t i=8;i<part.size();i+=4)brand|=big(part.subspan(i))==0x6a786c20;
        }else if(type==0x6a786c63){
            require(brand&&!complete&&!next&&!part.empty(),"Invalid JPEG XL codestream box");
            raw=part;complete=true;
        }else if(type==0x6a786c70){
            unsigned seq=unsigned(big(part));
            require(brand&&!complete&&(seq&0x7fffffff)==next&&part.size()>4,"Invalid JPEG XL fragment order");
            ++next;complete=(seq>>31)!=0;
            joined.insert(joined.end(),part.begin()+4,part.end());
        }else if(type==0x6a786c6c){
            require(!next&&!complete&&part.size()==1&&(part[0]==5||part[0]==10),"Invalid JPEG XL level");
        }else require(brand&&type!=0x4a584c20,"Invalid JPEG XL signature box");
    }
    require(complete,"Incomplete JPEG XL container");
    return next?Bytes(joined):raw;
}
std::pair<unsigned,unsigned> dimensions(Bits& b){
    bool compact=b.get()!=0;
    auto side=[&]{return compact?8*(b.get(5)+1):b.choice({1,9},{1,13},{1,18},{1,30});};
    unsigned h=side(),ratio=b.get(3);
    constexpr unsigned a[]={0,1,6,4,3,16,5,2},d[]={1,1,5,3,2,9,4,1};
    unsigned w=ratio?unsigned(u64(h)*a[ratio]/d[ratio]):side();
    require(w&&h&&w<=262144&&h<=262144&&u64(w)*h<=33554432,"JPEG XL image size limit");
    return {w,h};
}
unsigned depth(Bits& b){
    require(!b.get(),"Unsupported floating point JPEG XL");
    auto n=b.choice(8,10,12,{1,6});require(n<=16,"JPEG XL precision limit");return n;
}
}
Reader::Reader(Bytes src):bits{unpack(src,assembled)}{
    auto& b=bits;
    require(b.get(16)==0xaff,"JPEG XL signature missing");
    auto [w,h]=dimensions(b);info.width=w;info.height=h;
    if(!b.get()){
        bool extra=b.get()!=0;
        if(extra){
            info.orientation=b.get(3)+1;
            if(b.get())dimensions(b);
            require(!b.get(),"JPEG XL embedded preview");
            if((info.animated=b.get()!=0)){
                info.tps=b.choice(100,1000,{1,10},{1,30});
                info.den=b.choice(1,1001,{1,8},{1,10});
                info.loops=b.choice(0,{0,3},{0,16},{0,32});info.timecodes=b.get()!=0;
            }
        }
        info.depth=depth(b);b.get();
        auto ec=b.choice(0,1,{2,4},{1,12});
        require(ec<=1,"Unsupported JPEG XL extra channels");
        if(ec){
            if(b.get())info.alpha=8;
            else {
                require(!b.enumeration(),"Unsupported JPEG XL channel type");
                info.alpha=depth(b);require(!b.choice(0,3,4,{1,3}),"Subsampled JPEG XL alpha");
                b.name();info.associated=b.get()!=0;
            }
        }
        info.xyb=b.get()!=0;
        if(!b.get()){
            require(!b.get(),"JPEG XL ICC profile");
            unsigned color=b.enumeration();require(color<=1,"Unsupported JPEG XL colour space");
            info.gray=color==1;require(b.enumeration()==1,"JPEG XL white point");
            if(!info.gray)info.primaries=b.enumeration();
            require(info.primaries==1||info.primaries==9||info.primaries==11,"JPEG XL primaries");
            require(!b.get(),"JPEG XL custom gamma");
            info.transfer=b.enumeration();require(b.enumeration()<=3,"JPEG XL rendering intent");
        }
        if(extra&&!b.get()){
            float peak=b.half(),black=b.half();b.get();float knee=b.half();
            info.peak=peak;
            require(peak>0&&black>=0&&black<=peak&&knee>=0,"JPEG XL tone mapping");
        }
        b.extensions();
    }
    if(!b.get()){
        if(info.xyb)require(b.get()!=0,"JPEG XL custom XYB matrix");
        require(!b.get(3),"JPEG XL resampling kernels");
    }
    b.align();
}
Frame Reader::frame(){
    Frame f;
    auto& b=bits;f.w=info.width;f.h=info.height;
    if(!b.get()){
        require(b.get(2)==0,"Unsupported JPEG XL frame type");
        f.modular=b.get()!=0;
        auto flags=b.wide();require(!(flags&~u64(128)),"JPEG XL auxiliary frame tools");
        f.skipSmooth=(flags&128)!=0;
        if(!info.xyb)require(!b.get(),"JPEG XL YCbCr");
        require(!b.get(2)&&(!info.alpha||!b.get(2)),"JPEG XL resampled frame");
        if(f.modular)f.group=128u<<b.get(2);
        else if(info.xyb){f.xScale=b.get(3);f.bScale=b.get(3);}
        require(b.choice(1,2,3,{4,3})==1,"JPEG XL progressive passes");
        require(!b.get(),"JPEG XL frame crop");
        require(!b.choice(0,1,2,{3,2})&&(!info.alpha||!b.choice(0,1,2,{3,2})),"JPEG XL frame blending");
        if(info.animated){f.duration=b.choice(0,1,{0,8},{0,32});if(info.timecodes)b.get(32);}
        f.last=b.get()!=0;
        if(!f.last){unsigned ref=b.get(2);if(!f.duration||ref)b.get();}
        b.name();
        if(!b.get()){
            f.gab=b.get()!=0;
            if(f.gab)require(!b.get(),"JPEG XL custom smoothing");
            f.epf=b.get(2);
            if(f.epf)require(!f.modular&&!b.get()&&!b.get()&&!b.get(),"JPEG XL custom filtering");
            b.extensions();
        }
        b.extensions();
    }
    info.modular=f.modular;
    f.gx=(f.w+f.group-1)/f.group;f.gy=(f.h+f.group-1)/f.group;
    f.lx=(f.gx+7)/8;f.ly=(f.gy+7)/8;
    unsigned entries=f.count()==1?1:2+f.count()+f.lfCount();
    List<unsigned> order;
    if(b.get()){
        Model m(b,8);Stream reader(b,m);
        unsigned n=reader.take(std::min<unsigned>(std::bit_width(entries),7));
        require(n<=entries&&entries<=8192,"JPEG XL directory permutation size");
        List<unsigned> available(entries);std::iota(available.begin(),available.end(),0u);
        unsigned index=0;
        for(unsigned i=0;i<n;++i){
            index=reader.take(std::min<unsigned>(std::bit_width(index),7));
            require(index<available.size(),"Invalid JPEG XL directory index");
            order.push_back(available[index]);available.erase(available.begin()+index);
        }
        order.insert(order.end(),available.begin(),available.end());
        reader.finish();
    }
    b.align();
    List<unsigned> lengths(entries);
    for(auto& n:lengths)n=b.choice({0,10},{1024,14},{17408,22},{4211712,30});
    b.align();
    for(auto n:lengths){
        require(n<=b.data.size()-b.pos/8,"Truncated JPEG XL section");
        f.sections.push_back(b.data.subspan(b.pos/8,n));b.pos+=size_t(n)*8;
    }
    if(!order.empty()){
        auto sections=f.sections;
        for(unsigned i=0;i<entries;i++)f.sections[i]=sections[order[i]];
    }
    require(!f.sections.front().empty(),"Missing JPEG XL global data");
    return f;
}
namespace {
void groups(const Frame& f,const JxlInfo& info,Planes& p,const Tree* tree,unsigned start){
    for(unsigned c=start;c<p.size();++c)p[c].allocate();
    for(unsigned i=0;i<f.count();i++){
        unsigned x=i%f.gx*f.group,y=i/f.gx*f.group;
        unsigned w=std::min(f.group,f.w-x),h=std::min(f.group,f.h-y);
        Planes tile(p.size()-start,Plane{w,h,{}});
        Bits data{f.sections.at(2+f.lfCount()+i)};
        Modular local;
        local.read(data,tile,tree,18+3*f.lfCount()+i);
        data.end();local.invert(tile,info.depth);
        require(tile.size()==p.size()-start,"Invalid JPEG XL tile channels");
        for(unsigned c=start;c<p.size();++c){
            auto& src=tile[c-start];auto& dst=p[c];
            require(src.w==w&&src.h==h&&dst.w==f.w&&dst.h==f.h,"JPEG XL tile extent");
            for(unsigned r=0;r<h;++r)std::copy_n(&src.at(0,r),w,&dst.at(x,y+r));
        }
    }
}
uint8_t normalized(int v,unsigned depth){
    auto max=(1<<depth)-1;
    return uint8_t((std::clamp(v,0,max)*255+max/2)/max);
}
}
Image Reader::image(const Frame& f){
    Bits b{f.sections[0]};
    std::array<float,3> dq{1.f/32,1.f/4,1.f/2};
    if(!b.get())for(auto& v:dq){v=b.half();require(v>0,"JPEG XL dequant scale");}
    if(!f.modular)return vardct(f,info,b,dq);
    require(!info.xyb&&!f.gab&&!f.epf,"JPEG XL modular colour transform or filter");

    std::unique_ptr<Tree> tree;
    if(b.get())tree=std::make_unique<Tree>(b);
    unsigned channels=(info.gray?1:3)+unsigned(info.alpha!=0);
    Planes p(channels,Plane{f.w,f.h,{}});
    Modular main;
    main.read(b,p,tree.get(),0,f.group);b.end();
    if(f.count()>1){
        for(unsigned i=1;i<2+f.lfCount();i++)require(f.sections[i].empty(),"JPEG XL extra group");
        groups(f,info,p,tree.get(),main.meta);
    }
    main.invert(p,info.depth);
    require(p.size()==channels,"Invalid JPEG XL color channels");
    for(auto& plane:p)require(plane.data.size()==size_t(f.w)*f.h,"JPEG XL plane length");
    if(info.transfer!=13||info.primaries!=1)return colorDisplay(info,p);
    Image im{f.w,f.h,{}};im.pixels.resize(size_t(f.w)*f.h*4);
    for(size_t i=0;i<p[0].data.size();++i){
        uint8_t a=info.alpha?normalized(p.back().data[i],info.alpha):255;
        im.pixels[i*4+3]=a;
        for(unsigned c=0;c<3;++c){
            unsigned v=normalized(p[info.gray?0:2-c].data[i],info.depth);
            if(info.associated&&a)v=std::min(255u,(v*255+a/2)/a);
            im.pixels[i*4+c]=uint8_t(v);
        }
    }
    return im;
}
}
JxlInfo jxl_info(std::span<const uint8_t> b){
    jxl::Reader r(b);r.frame();return r.info;
}
namespace {
Image oriented(Image src,unsigned o){
    if(o==1)return src;
    Image dst{src.width,src.height,{}};dst.pixels.resize(src.pixels.size());
    if(o>=5)std::swap(dst.width,dst.height);
    for(unsigned y=0;y<src.height;y++)for(unsigned x=0;x<src.width;x++){
        unsigned u=o>=5?y:x,v=o>=5?x:y;
        if(o==2||o==3||o==6||o==7)u=dst.width-1-u;
        if(o==3||o==4||o==7||o==8)v=dst.height-1-v;
        std::copy_n(src.pixels.data()+4*(y*src.width+x),4,dst.pixels.data()+4*(v*dst.width+u));
    }
    return dst;
}
}
JxlPlayback::JxlPlayback(std::span<const uint8_t> bytes,bool poster){
    jxl::Reader r(bytes);
    const auto& j=r.info;loops_=j.loops;
    const auto area=uint64_t(j.width)*j.height;
    for(unsigned frame=0;;++frame){
        jxl::require(frame<512&&(!j.animated||area*(frame+1)<=67108864),"JPEG XL animation work limit");
        auto f=r.frame();
        jxl::require(j.animated||f.last,"JPEG XL reference frame");
        if(!poster||frames_.empty()){
            auto im=r.image(f);
            if(f.duration||f.last){
                frames_.push_back(oriented(std::move(im),j.orientation));
                double ms=1000.*f.duration*j.den/j.tps;
                delays_.push_back(uint32_t(std::clamp(ms+.5,10.,3600000.)));
            }
        }
        if(f.last)break;
    }
    r.bits.end(false);
    done_=frames_.size()==1;
}
bool JxlPlayback::advance()noexcept{
    if(done_)return false;
    if(current_+1<frames_.size()){++current_;return true;}
    ++plays_;
    if(loops_&&plays_>=loops_){done_=true;return false;}
    current_=0;return true;
}
Image decode_jxl(std::span<const uint8_t> b){
    return JxlPlayback(b,true).release_image();
}
}
