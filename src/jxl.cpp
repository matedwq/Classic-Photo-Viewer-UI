#include "jxl_transform.hpp"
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
    Frame f;f.sources=&refs;
    auto& b=bits;f.w=info.width;f.h=info.height;
    if(!b.get()){
        auto type=b.get(2);f.reference=type==2;
        require(type!=1,"Unsupported JPEG XL LF frame");
        f.modular=b.get()!=0;
        auto flags=b.wide();f.patches=(flags&2)!=0;require(!(flags&~u64(130)),"JPEG XL auxiliary frame tools");
        f.skipSmooth=(flags&128)!=0;
        if(!info.xyb&&(f.ycbcr=b.get()!=0)){
            unsigned cb=b.get(2),y=b.get(2),cr=b.get(2);
            require(!cb&&!cr&&!f.modular&&!info.alpha,"Unsupported JPEG XL sampling");
            f.subX=y==1||y==2;f.subY=y==1||y==3;
        }
        require(!b.get(2)&&(!info.alpha||!b.get(2)),"JPEG XL resampled frame");
        if(f.modular)f.group=128u<<b.get(2);
        else if(info.xyb){f.xScale=b.get(3);f.bScale=b.get(3);}
        if(!f.reference)f.passes=b.choice(1,2,3,{4,3});
        if(f.passes>1){
            require(!f.modular&&!info.alpha,"JPEG XL progressive modular layers");
            unsigned levels=b.choice(0,1,2,{3,1});
            require(levels<f.passes,"JPEG XL progressive levels");
            for(unsigned i=0;i+1<f.passes;i++)f.shifts[i]=b.get(2);
            for(unsigned i=0;i<levels;i++)b.get(2);
            for(unsigned i=0;i<levels;i++)require(b.choice(0,1,2,{0,3})<f.passes,"Invalid JPEG XL pass index");
        }
        if(b.get()){
            require(f.reference,"JPEG XL frame crop");
            auto side=[&]{return b.choice({0,8},{256,11},{2304,14},{18688,30});};
            f.w=side();f.h=side();
            require(f.w&&f.h&&f.w<=262144&&f.h<=262144&&u64(f.w)*f.h<=8388608,"JPEG XL reference size");
        }
        if(!f.reference){
            require(!b.choice(0,1,2,{3,2})&&(!info.alpha||!b.choice(0,1,2,{3,2})),"JPEG XL frame blending");
            if(info.animated){f.duration=b.choice(0,1,{0,8},{0,32});if(info.timecodes)b.get(32);}
            f.last=b.get()!=0;
        }else f.last=false;
        if(!f.last){
            f.slot=b.get(2);
            if(f.reference||!f.duration||f.slot){
                bool encoded=b.get()!=0;
                require(!f.reference||encoded||!info.xyb,"JPEG XL converted reference");
            }
        }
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
    area+=u64(f.w)*f.h;
    require(area<=67108864,"JPEG XL frame work limit");
    if(!f.reference&&!info.frames){info.modular=f.modular;info.ycbcr=f.ycbcr;}
    if(!f.reference&&(f.duration||f.last))++info.frames;
    info.work=area;++info.sections;
    f.gx=(f.w+f.group-1)/f.group;f.gy=(f.h+f.group-1)/f.group;
    f.lx=(f.gx+7)/8;f.ly=(f.gy+7)/8;
    unsigned entries=f.count()*f.passes==1?1:2+f.count()*f.passes+f.lfCount();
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
uint8_t normalized(int v,unsigned depth){
    auto max=(1<<depth)-1;
    return uint8_t((std::clamp(v,0,max)*255+max/2)/max);
}
}
void readPatches(Bits& b,Frame& f,const JxlInfo& j){
    Model model(b,10);Stream in(b,model);
    unsigned sets=in.take(0);
    require(sets<=65536,"JPEG XL patch set limit");
    u64 pixels=0;
    while(sets--){
        unsigned id=in.take(1);require(id<4,"JPEG XL reference index");
        const auto& ref=f.sources->at(id).planes;
        require(!ref.empty(),"Missing JPEG XL reference");
        auto sx=in.take(3),sy=in.take(3),w=in.take(2)+1,h=in.take(2)+1;
        require(w&&h&&u64(sx)+w<=ref[0].w&&u64(sy)+h<=ref[0].h,"JPEG XL patch outside source");
        unsigned n=in.take(7)+1;
        require(n&&n<=262144-f.copies.size(),"JPEG XL patch count");
        pixels+=u64(w)*h*n;require(pixels<=16777216+u64(f.w)*f.h*8,"JPEG XL patch work limit");
        i64 x=0,y=0;
        for(unsigned i=0;i<n;i++){
            if(!i){x=in.take(4);y=in.take(4);}
            else{x+=sign(in.take(6));y+=sign(in.take(6));}
            require(x>=0&&y>=0&&x+w<=f.w&&y+h<=f.h,"JPEG XL patch outside frame");
            unsigned blend=in.take(5),alpha=j.alpha?in.take(5):0;
            require(blend<=2&&alpha<=2,"Unsupported JPEG XL patch blend");
            f.copies.push_back({id,sx,sy,w,h,int(x),int(y),blend,alpha});
        }
    }
    in.finish();
}
Image Reader::image(Frame& f){
    Bits b{f.sections[0]};
    if(f.patches)readPatches(b,f,info);
    std::array<float,3> dq{1.f/32,1.f/4,1.f/2};
    if(!b.get())for(auto& v:dq){v=b.half();require(v>0,"JPEG XL dequant scale");}
    require(!f.reference||f.modular,"JPEG XL VarDCT reference");
    if(!f.modular)return vardct(f,info,b,dq);
    require(!f.gab&&!f.epf,"JPEG XL modular filter");

    std::unique_ptr<Tree> tree;
    if(b.get())tree=std::make_unique<Tree>(b);
    unsigned channels=(info.gray&&!info.xyb?1:3)+unsigned(info.alpha!=0);
    Planes p(channels,Plane{f.w,f.h,{}});
    Modular main;
    main.read(b,p,tree.get(),0,f.group);b.end();
    if(f.count()>1){
        for(unsigned i=0;i<f.lfCount();++i){
            Bits lf{f.sections[1+i]};main.group(lf,p,tree.get(),f,i,true,info.depth);lf.end();
        }
        require(f.sections[1+f.lfCount()].empty(),"Unexpected JPEG XL HF section");
        for(unsigned i=0;i<f.count();++i){
            Bits part{f.sections[2+f.lfCount()+i]};main.group(part,p,tree.get(),f,i,false,info.depth);part.end();
        }
    }
    main.invert(p,info.depth);
    require(p.size()==channels,"Invalid JPEG XL color channels");
    for(auto& plane:p)require(plane.data.size()==size_t(f.w)*f.h,"JPEG XL plane length");
    if(f.reference){
        require(!f.patches,"JPEG XL nested patch reference");
        refs[f.slot]={std::move(p),dq};return {};
    }
    if(info.xyb){
        unsigned stride=(f.w+7)&~7u;
        require(size_t(stride)*((f.h+7)&~7u)<=33554432,"JPEG XL padded scene size");
        Grid pixels(size_t(stride)*((f.h+7)&~7u));
        for(unsigned y=0;y<f.h;++y)for(unsigned x=0;x<f.w;++x){
            auto i=y*f.w+x;
            pixels[y*stride+x]={p[1].data[i]*dq[0]/128,p[0].data[i]*dq[1]/128,(p[2].data[i]+p[0].data[i])*dq[2]/128};
        }
        return display(pixels,f,info,info.alpha?&p.back():nullptr,{});
    }
    for(const auto& patch:f.copies){
        auto& q=refs[patch.ref].planes;
        require(q.size()==p.size(),"JPEG XL reference channels");
        for(unsigned c=0;c<channels;++c){
            auto mode=(info.alpha&&c+1==channels)?patch.alpha:patch.color;
            if(!mode)continue;
            for(unsigned y=0;y<patch.h;++y)for(unsigned x=0;x<patch.w;++x){
                auto& dst=p[c].at(patch.dx+x,patch.dy+y);
                auto v=q[c].at(patch.sx+x,patch.sy+y);
                i64 sum=mode==1?v:i64(dst)+v;
                require(sum>=-0x3fffffff&&sum<=0x3fffffff,"JPEG XL patch sample range");
                dst=int(sum);
            }
        }
    }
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
    jxl::Reader r(b);
    for(unsigned n=0;n<512;++n){
        auto f=r.frame();
        jxl::require(f.reference||r.info.animated||f.last,"JPEG XL unexpected intermediate frame");
        if(f.last){r.bits.end(false);return r.info;}
    }
    throw std::runtime_error("Too many JPEG XL frames");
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
    for(unsigned frame=0;;++frame){
        jxl::require(frame<512,"JPEG XL animation work limit");
        auto f=r.frame();
        if(f.reference){if(!poster||frames_.empty())r.image(f);continue;}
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
